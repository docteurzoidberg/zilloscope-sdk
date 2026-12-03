//! What the add-on's two programs share, written once: the relay (addon/relay) and the cast (addon/cast) read the
//! same options, write the same log, and one writes the E1.31 packets the other reads.
//! - `logging`: one line per event, the time first;
//! - `options`: the values of /data/options.json, a display's slug (the path of its card WebSocket and its gallery);
//! - `e131`: E1.31 data packets, written by the cast and read by the relay;
//! - `http`: the HTTP server, with the limits axum::serve does not set;
//! - `shutdown_signal`: SIGTERM or Ctrl+C.

/// The add-on's version (its config.yaml, given by tools/build_addon.py at the build), else the crate's.
pub const VERSION: &str = match option_env!("ZS_ADDON_VERSION") {
    Some(version) => version,
    None => env!("CARGO_PKG_VERSION"),
};

pub mod e131;
pub mod http;
pub mod logging;
pub mod options;

/// Ends at SIGTERM (the Supervisor stops the add-on) or Ctrl+C.
pub async fn shutdown_signal() {
    let mut terminate = tokio::signal::unix::signal(tokio::signal::unix::SignalKind::terminate()).expect("SIGTERM");
    tokio::select! {
        _ = tokio::signal::ctrl_c() => {},
        _ = terminate.recv() => {},
    }
}
