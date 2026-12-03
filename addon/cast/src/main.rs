//! Zilloscope cast: a display as a casting target for Home Assistant. A DLNA renderer that
//! plays what it is sent with ffmpeg and streams the frames over E1.31 to the relay, or to the device without a
//! relay, as one more sACN source: no call to Home Assistant or to the device's API, the device enters and leaves its
//! stream mode by itself.
//!
//! `serve` is the renderer (what the add-on runs); `play` plays a file or URL as the renderer does; `still` sends a
//! raw RGB picture.
//!
//! Exit codes: 0 normal end, 2 usage or settings, 3 unreadable file or media, 4 network, 5 ffmpeg missing or failed.

mod cid;
mod config;
mod description;
mod dmr;
mod engine;
mod gena;
mod player;
mod renderer;
mod sender;
mod ssdp;
mod testcard;
mod xml;

// Shared with the relay (addon/common): E1.31 packets, the HTTP server with its limits, the log
use zilloscope_common::{e131, http, logging, shutdown_signal};

use std::net::{Ipv4Addr, SocketAddr};
use std::path::Path;
use std::process::ExitCode;
use std::time::{Duration, Instant};

use serde_json::Value;

use config::{Config, split_target};
use engine::{Command, Phase, frame_clock};
use logging::log;
use player::Output;
use sender::{Sender, Stats};

const USAGE: &str = "\
Usage: zilloscope-cast serve [OPTIONS]
       zilloscope-cast play FILE|URL [OPTIONS]
       zilloscope-cast still [FILE] [OPTIONS]
       zilloscope-cast ids

  serve   The DLNA renderer (UPnP MediaRenderer) Home Assistant and the apps cast to, until Ctrl+C.
  play    Play a video, picture, animated GIF or audio cover with ffmpeg, as the renderer does: a video until
          its end, a GIF looping, a picture held, a cover for the length of the audio.
  still   Send a still picture over E1.31, then end the stream.
          FILE: raw RGB, width x height x 3 bytes, rows from the top-left corner, such as
          ffmpeg -i picture.png -vf scale=192:64 -f rawvideo -pix_fmt rgb24 picture.rgb
          Without FILE: a test card (border, corners: red top-left, green top-right, blue bottom-left).
  ids     The CID of each renderer serve starts, created if missing, one line each (the add-on runs it as root:
          the renderers then only read theirs, without the right to write in /data).

Options:
  --target HOST[:PORT]   the relay, or the device without a relay (port 5568 by default)
  --priority N           sACN priority, 0 to 200
  --fit MODE             fit (black bars), fill (cropped) or stretch
  --name NAME            serve: the name shown in Home Assistant and the apps
  --http-port PORT       serve: UPnP descriptions, control and events (8772)
  --start SECONDS        play: start a video there
  --duration SECONDS     play, still: stop after this long (else at the end of the media, or Ctrl+C)

Settings: /data/options.json, then ZS_CAST_* environment variables (name, target, universe, width, height,
priority, fps, fit, data_dir, http_port); the options above override them.";

/// The source name receivers show.
const SOURCE_NAME: &str = "Zilloscope cast";

fn fail(code: u8, message: &str) -> ExitCode {
    log(message);
    ExitCode::from(code)
}

#[derive(Clone, Copy, PartialEq)]
enum Mode {
    Serve,
    Play,
    Still,
}

struct Invocation {
    mode: Mode,
    input: Option<String>,
    start: f64,
    duration: Option<Duration>,
}

fn seconds(value: &str) -> Result<f64, String> {
    value.parse::<f64>().ok().filter(|s| s.is_finite() && *s >= 0.0).ok_or(format!("not seconds: {value}"))
}

/// The command line, over the settings.
fn parse_args(args: &[String], config: &mut Config) -> Result<Invocation, String> {
    let mode = match args.first().map(String::as_str) {
        Some("serve") => Mode::Serve,
        Some("play") => Mode::Play,
        Some("still") => Mode::Still,
        _ => return Err(USAGE.into()),
    };
    let mut command = Invocation { mode, input: None, start: 0.0, duration: None };
    let mut rest = args[1..].iter();
    while let Some(arg) = rest.next() {
        let Some(option) = arg.strip_prefix("--") else {
            if mode == Mode::Serve || command.input.replace(arg.clone()).is_some() {
                return Err(format!("unexpected argument {arg}"));
            }
            continue;
        };
        let value = rest.next().ok_or(format!("--{option}: value missing"))?;
        match option {
            "target" | "priority" | "fit" | "name" => config.set(option, &Value::String(value.clone()))?,
            "http-port" => config.set("http_port", &Value::String(value.clone()))?,
            "start" => command.start = seconds(value)?,
            "duration" => command.duration = Some(Duration::from_secs_f64(seconds(value)?)),
            _ => return Err(format!("unknown option --{option}\n\n{USAGE}")),
        }
    }
    config.check()?;
    if config.target.is_empty() {
        return Err("no target: set the target option, ZS_CAST_TARGET or --target".into());
    }
    if mode == Mode::Play && command.input.is_none() {
        return Err("play: a file or URL is needed".into());
    }
    Ok(command)
}

#[tokio::main(flavor = "current_thread")]
async fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    if !matches!(args.first().map(String::as_str), Some("serve" | "play" | "still" | "ids")) {
        eprintln!("{USAGE}");
        return ExitCode::from(2);
    }
    // ZS_OPTIONS_FILE: another options file, to try a configuration outside Home Assistant.
    let options_file = std::env::var("ZS_OPTIONS_FILE").unwrap_or_else(|_| "/data/options.json".into());
    let options_file = Path::new(&options_file);
    if args.first().map(String::as_str) == Some("ids") {
        return ids(options_file, |name| std::env::var(name).ok());
    }
    if args.first().map(String::as_str) == Some("serve") && std::env::var_os("ZS_CAST_DISPLAY").is_none() {
        match config::renderers(options_file) {
            Ok(Some(indices)) if indices.is_empty() => {
                // The add-on's relay keeps running: wait for the add-on to stop.
                log("cast service off (option cast)");
                shutdown_signal().await;
                return ExitCode::SUCCESS;
            }
            Ok(Some(indices)) => return serve_all(&args, &indices).await,
            Ok(None) => {}
            Err(error) => return fail(2, &format!("settings: {error}")),
        }
    }
    let mut config = match Config::load(options_file, |name| std::env::var(name).ok()) {
        Ok(config) => config,
        Err(error) => return fail(2, &format!("settings: {error}")),
    };
    let command = match parse_args(&args, &mut config) {
        Ok(command) => command,
        Err(error) => return fail(2, &error),
    };

    let (host, port) = split_target(&config.target);
    let target: SocketAddr = match tokio::net::lookup_host((host.as_str(), port)).await {
        Ok(mut addresses) => match addresses.find(SocketAddr::is_ipv4) {
            Some(address) => address,
            None => return fail(4, &format!("target {host}: no IPv4 address")),
        },
        Err(error) => return fail(4, &format!("target {host}: {error}")),
    };
    let cid = match cid::load_or_create(&config.data_dir.join("cid")) {
        Ok(cid) => cid,
        Err(error) => return fail(2, &format!("CID in {}: {error}", config.data_dir.display())),
    };
    let source = e131::Source { cid, name: SOURCE_NAME.into(), priority: config.priority };
    let sender = match Sender::new(target, source, config.universe, config.lights(), config.fps).await {
        Ok(sender) => sender,
        Err(error) => return fail(4, &format!("udp: {error}")),
    };
    let to = format!(
        "{target} ({}x{}, universes {}-{}, priority {}, CID {})",
        config.width,
        config.height,
        config.universe,
        config.universe as usize + e131::universe_count(config.lights()) - 1,
        config.priority,
        cid::format(&cid)
    );

    let started = Instant::now();
    let (result, stats) = match command.mode {
        Mode::Serve => return serve(&config, sender, &to, &format!("uuid:{}", cid::format(&cid))).await,
        Mode::Play => play(&command, &config, sender, &to).await,
        Mode::Still => still(&command, &config, sender, &to).await,
    };
    let summary = format!(
        "after {:.1} s: {} frame(s), {} packets, {} send errors",
        started.elapsed().as_secs_f64(),
        stats.frames,
        stats.packets,
        stats.errors
    );
    match result {
        Ok(reason) => {
            log(&format!("end ({reason}) {summary}"));
            if stats.packets == 0 { ExitCode::from(4) } else { ExitCode::SUCCESS }
        }
        Err((code, error)) => fail(code, &format!("{error}; end {summary}")),
    }
}

type Outcome = Result<&'static str, (u8, String)>;

/// Waits for `duration` if given, else forever.
async fn after(duration: Option<Duration>) {
    match duration {
        Some(duration) => tokio::time::sleep(duration).await,
        None => std::future::pending().await,
    }
}

fn output(config: &Config) -> Output {
    Output { width: config.width, height: config.height, fps: config.fps, fit: config.fit }
}

async fn still(command: &Invocation, config: &Config, mut sender: Sender, to: &str) -> (Outcome, Stats) {
    let frame_size = config.lights() * 3;
    let (frame, what) = match &command.input {
        Some(path) => match std::fs::read(path) {
            Ok(bytes) if bytes.len() == frame_size => (bytes, path.clone()),
            Ok(bytes) => {
                let expected = format!("{} x {} x 3 = {frame_size}", config.width, config.height);
                return (Err((3, format!("{path}: {} bytes, expected {expected}", bytes.len()))), sender.stats);
            }
            Err(error) => return (Err((3, format!("{path}: {error}"))), sender.stats),
        },
        None => (testcard::draw(config.width as usize, config.height as usize), "the test card".to_string()),
    };
    log(&format!("casting {what} to {to}"));
    sender.frame(&frame).await;
    let mut every = frame_clock(config.fps);
    let end = after(command.duration);
    tokio::pin!(end);
    let result = loop {
        tokio::select! {
            _ = every.tick() => sender.tick().await,
            _ = &mut end => break Ok("duration"),
            _ = shutdown_signal() => break Ok("signal"),
        }
    };
    sender.terminate().await;
    (result, sender.stats)
}

/// The exit code of a playing error.
fn error_code(error: &str) -> u8 {
    if error.contains("not installed") || error.starts_with("ffmpeg") { 5 } else { 3 }
}

async fn play(command: &Invocation, config: &Config, sender: Sender, to: &str) -> (Outcome, Stats) {
    let url = command.input.clone().unwrap_or_default();
    log(&format!("casting {url} (fit {:?}) to {to}", config.fit));
    let (engine, task) = engine::start(sender, output(config));
    let seq = engine.send(Command::Play { url, art: None, start: command.start });
    let mut status = engine.watch();
    let end = after(command.duration);
    tokio::pin!(end);
    let result = tokio::select! {
        done = status.wait_for(|s| s.seq >= seq && s.phase == Phase::Idle) => {
            match done.map(|s| s.error.clone()).unwrap_or(None) {
                None => Ok("end of the media"),
                Some(error) => Err((error_code(&error), error)),
            }
        }
        _ = &mut end => Ok("duration"),
        _ = shutdown_signal() => Ok("signal"),
    };
    drop(engine); // the engine ends the stream
    let stats = task.await.unwrap_or_default();
    (result, stats)
}

async fn serve(config: &Config, sender: Sender, to: &str, udn: &str) -> ExitCode {
    let listener = match tokio::net::TcpListener::bind((Ipv4Addr::UNSPECIFIED, config.http_port)).await {
        Ok(listener) => listener,
        Err(error) => return fail(4, &format!("http port {}: {error}", config.http_port)),
    };
    let ssdp = match ssdp::Ssdp::bind(udn, config.http_port, ssdp::PORT) {
        Ok(ssdp) => ssdp,
        Err(error) => return fail(4, &format!("ssdp, udp port {}: {error}", ssdp::PORT)),
    };
    let (engine, _task) = engine::start(sender, output(config));
    let dmr = dmr::Dmr::new(&config.name, udn, engine);
    tokio::spawn(dmr::events(dmr.clone()));
    tokio::spawn(ssdp.clone().answer());
    tokio::spawn(ssdp.clone().advertise());
    // With the address of each client: an event subscription calls back to it only (gena::callbacks)
    let http =
        http::serve(listener, dmr::router(dmr.clone()), config.allowed_sources.clone(), config.host_names.clone());
    let here = ssdp::local_address_toward(ssdp::MULTICAST).unwrap_or(Ipv4Addr::LOCALHOST);
    log(&format!(
        "renderer \"{}\" ({udn}) at http://{here}:{}{}, casting to {to}",
        config.name,
        config.http_port,
        description::DESCRIPTION_PATH
    ));
    // Without its HTTP server, a renderer that still announced itself would fail every command: it ends, and
    // serve_all starts it again.
    let failed = tokio::select! {
        _ = http => Some("stopped".to_string()),
        _ = shutdown_signal() => None,
    };
    ssdp.announce("ssdp:byebye").await;
    dmr::stop(&dmr).await;
    if let Some(error) = failed {
        return fail(4, &format!("http server: {error}"));
    }
    log("end (signal)");
    ExitCode::SUCCESS
}

/// Several displays: one renderer per display, each this program again with ZS_CAST_DISPLAY set. A renderer that
/// ends by itself is started again, alone (the others go on), after a wait that doubles at each new end (1 s to
/// 60 s; back to 1 s after a minute of running); a signal stops them all.
/// `ids`: the CID of each renderer `serve` starts (of the single display without a list), created if missing.
fn ids(options_file: &Path, env: impl Fn(&str) -> Option<String>) -> ExitCode {
    let indices = match config::renderers(options_file) {
        Ok(Some(indices)) => indices.into_iter().map(Some).collect(),
        Ok(None) => vec![None],
        Err(error) => return fail(2, &format!("settings: {error}")),
    };
    for index in indices {
        let lookup = |name: &str| match index {
            Some(index) if name == "ZS_CAST_DISPLAY" => Some(index.to_string()),
            _ => env(name),
        };
        let config = match Config::load(options_file, lookup) {
            Ok(config) => config,
            Err(error) => return fail(2, &format!("settings: {error}")),
        };
        match cid::load_or_create(&config.data_dir.join("cid")) {
            Ok(cid) => println!("{}: {}", config.name, cid::format(&cid)),
            Err(error) => return fail(2, &format!("CID in {}: {error}", config.data_dir.display())),
        }
    }
    ExitCode::SUCCESS
}

async fn serve_all(args: &[String], indices: &[usize]) -> ExitCode {
    let program = match std::env::current_exe() {
        Ok(program) => program,
        Err(error) => return fail(2, &format!("cannot find this program: {error}")),
    };
    let start = |index: usize| {
        tokio::process::Command::new(&program).args(args).env("ZS_CAST_DISPLAY", index.to_string()).spawn()
    };
    struct Renderer {
        index: usize,
        child: Option<tokio::process::Child>,
        started: tokio::time::Instant,
        wait: Option<Duration>,
        restart_at: tokio::time::Instant,
    }
    let now = tokio::time::Instant::now();
    let mut renderers: Vec<Renderer> = indices
        .iter()
        .map(|&index| Renderer { index, child: None, started: now, wait: None, restart_at: now })
        .collect();
    let supervise = async {
        loop {
            let now = tokio::time::Instant::now();
            for renderer in &mut renderers {
                let ended = match &mut renderer.child {
                    Some(child) => child.try_wait().ok().flatten().map(|status| status.to_string()),
                    None => None,
                };
                if let Some(status) = ended {
                    let wait = restart_wait(renderer.wait, now - renderer.started);
                    log(&format!(
                        "renderer {} ended by itself ({status}): started again in {} s",
                        renderer.index,
                        wait.as_secs()
                    ));
                    renderer.child = None;
                    renderer.wait = Some(wait);
                    renderer.restart_at = now + wait;
                }
                if renderer.child.is_none() && now >= renderer.restart_at {
                    match start(renderer.index) {
                        Ok(child) => {
                            renderer.child = Some(child);
                            renderer.started = now;
                        }
                        Err(error) => {
                            let wait = restart_wait(renderer.wait, Duration::ZERO);
                            log(&format!("renderer {}: {error}: tried again in {} s", renderer.index, wait.as_secs()));
                            renderer.wait = Some(wait);
                            renderer.restart_at = now + wait;
                        }
                    }
                }
            }
            tokio::time::sleep(Duration::from_millis(500)).await;
        }
    };
    log(&format!("{} renderer(s) started", indices.len()));
    tokio::select! {
        _ = supervise => {}
        _ = shutdown_signal() => {}
    }
    for child in renderers.iter_mut().filter_map(|r| r.child.as_mut()) {
        if let Some(pid) = child.id() {
            // SIGTERM, so that each renderer says ssdp:byebye.
            let _ = std::process::Command::new("kill").arg("-TERM").arg(pid.to_string()).status();
        }
    }
    for child in renderers.iter_mut().filter_map(|r| r.child.as_mut()) {
        if tokio::time::timeout(Duration::from_secs(5), child.wait()).await.is_err() {
            let _ = child.start_kill();
        }
    }
    ExitCode::SUCCESS
}

/// How long before a renderer that ended is started again: 1 s the first time, or after it ran a minute; else twice
/// the last wait, 60 s at most.
fn restart_wait(last: Option<Duration>, ran: Duration) -> Duration {
    const FIRST: Duration = Duration::from_secs(1);
    const LONGEST: Duration = Duration::from_secs(60);
    match last {
        Some(last) if ran < LONGEST => (last * 2).min(LONGEST),
        _ => FIRST,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_renderer_that_keeps_ending_waits_longer() {
        let second = Duration::from_secs(1);
        assert_eq!(restart_wait(None, Duration::ZERO), second);
        assert_eq!(restart_wait(Some(second), second), 2 * second);
        assert_eq!(restart_wait(Some(32 * second), second), 60 * second);
        assert_eq!(restart_wait(Some(60 * second), second), 60 * second);
        assert_eq!(restart_wait(Some(60 * second), 61 * second), second, "back to 1 s after a minute of running");
    }

    #[test]
    fn ids_creates_the_cid_of_each_renderer_once() {
        let dir = std::env::temp_dir().join(format!("zilloscope-cast-ids-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let options = dir.join("options.json");
        std::fs::write(
            &options,
            format!(
                r#"{{"data_dir": "{}", "displays": [
            {{"name": "Megazillo", "width": 192, "height": 64, "universe": 1}},
            {{"name": "Off", "width": 8, "height": 8, "universe": 50, "cast": false}},
            {{"name": "Zillominee", "width": 35, "height": 25, "universe": 101}}]}}"#,
                dir.display()
            ),
        )
        .unwrap();
        assert_eq!(ids(&options, |_| None), ExitCode::SUCCESS);
        let megazillo = std::fs::read_to_string(dir.join("megazillo/cid")).unwrap();
        assert!(cid::parse(megazillo.trim()).is_some());
        assert!(dir.join("zillominee/cid").is_file());
        assert!(!dir.join("off").exists(), "a display without its renderer has no CID");
        assert_eq!(ids(&options, |_| None), ExitCode::SUCCESS);
        assert_eq!(std::fs::read_to_string(dir.join("megazillo/cid")).unwrap(), megazillo, "kept");
        std::fs::remove_dir_all(&dir).unwrap();
    }
}
