//! The renderer's UPnP state and actions, without the network: an action and the
//! engine's status in, the answer and the command for the engine out. The volume and mute are kept and given back,
//! and nothing else: there is no sound.

use crate::description::Service;
use crate::engine::{Command, Phase, Status};
use crate::player::is_web;
use crate::xml::{self, Didl, SoapCall, escape};

/// The media the renderer takes (GetProtocolInfo). dlna_dmr's media browser shows what matches these types exactly,
/// so they are listed one by one; sound is taken for its cover.
pub const SINK_PROTOCOLS: &[&str] = &[
    "video/mp4",
    "video/webm",
    "video/x-matroska",
    "video/quicktime",
    "video/x-msvideo",
    "video/mpeg",
    "video/mp2t",
    "application/vnd.apple.mpegurl",
    "application/x-mpegurl",
    "image/jpeg",
    "image/png",
    "image/gif",
    "image/webp",
    "image/bmp",
    "audio/mpeg",
    "audio/mp4",
    "audio/aac",
    "audio/flac",
    "audio/ogg",
    "audio/wav",
];

pub fn sink_protocol_info() -> String {
    SINK_PROTOCOLS.iter().map(|t| format!("http-get:*:{t}:*")).collect::<Vec<_>>().join(",")
}

#[derive(Debug, PartialEq)]
pub struct UpnpError {
    pub code: u16,
    pub description: &'static str,
}

const fn error(code: u16, description: &'static str) -> UpnpError {
    UpnpError { code, description }
}

const INVALID_ACTION: UpnpError = error(401, "Invalid Action");
const INVALID_ARGS: UpnpError = error(402, "Invalid Args");
/// A media the renderer does not open: not an http or https URL (ffmpeg would open a file of the add-on, or any of
/// its protocols, for whoever asks on the network).
const ILLEGAL_MIME_TYPE: UpnpError = error(714, "Illegal MIME-type");
const TRANSITION_NOT_AVAILABLE: UpnpError = error(701, "Transition not available");
const NO_CONTENTS: UpnpError = error(702, "No contents");
const SEEK_MODE_NOT_SUPPORTED: UpnpError = error(710, "Seek mode not supported");
const ILLEGAL_SEEK_TARGET: UpnpError = error(711, "Illegal seek target");
const INVALID_CONNECTION: UpnpError = error(706, "Invalid connection reference");
const INVALID_INSTANCE: UpnpError = error(718, "Invalid InstanceID");

#[derive(Debug, Default, PartialEq)]
pub struct Reply {
    /// Out arguments, in the order of the description.
    pub out: Vec<(&'static str, String)>,
    pub command: Option<Command>,
}

impl Reply {
    fn command(command: Command) -> Self {
        Self { out: Vec::new(), command: Some(command) }
    }
}

/// The media's URL as the renderer tells it to its subscribers and to whoever asks (events, GetMediaInfo,
/// GetPositionInfo): without Home Assistant's signature (authSig, valid 24 h), which ffmpeg alone needs.
fn unsigned(uri: &str) -> String {
    let Some((base, query)) = uri.split_once('?') else { return uri.to_string() };
    let kept: Vec<&str> = query.split('&').filter(|pair| !pair.starts_with("authSig=")).collect();
    if kept.is_empty() { base.to_string() } else { format!("{base}?{}", kept.join("&")) }
}

pub struct Renderer {
    uri: Option<String>,
    metadata: String,
    didl: Didl,
    volume: u16,
    mute: bool,
}

impl Default for Renderer {
    fn default() -> Self {
        Self { uri: None, metadata: String::new(), didl: Didl::default(), volume: 50, mute: false }
    }
}

impl Renderer {
    pub fn title(&self) -> Option<&str> {
        self.didl.title.as_deref()
    }

    pub fn transport_state(&self, status: &Status) -> &'static str {
        if self.uri.is_none() {
            return "NO_MEDIA_PRESENT";
        }
        match status.phase {
            Phase::Idle => "STOPPED",
            Phase::Loading => "TRANSITIONING",
            Phase::Playing => "PLAYING",
            Phase::Paused => "PAUSED_PLAYBACK",
        }
    }

    /// CurrentTransportActions. Never empty: async_upnp_client takes an empty list as "everything".
    pub fn transport_actions(&self, status: &Status) -> String {
        let mut actions = vec![];
        match self.transport_state(status) {
            "STOPPED" => actions.push("Play"),
            "PLAYING" if status.pausable() => actions.push("Pause"),
            "PAUSED_PLAYBACK" => actions.push("Play"),
            _ => {}
        }
        actions.push("Stop");
        if status.seekable && matches!(status.phase, Phase::Playing | Phase::Paused) {
            actions.push("Seek");
        }
        actions.join(",")
    }

    fn transport_status(status: &Status) -> &'static str {
        if status.phase == Phase::Idle && status.error.is_some() { "ERROR_OCCURRED" } else { "OK" }
    }

    fn duration(status: &Status) -> String {
        status.duration.map_or("NOT_IMPLEMENTED".into(), xml::hms)
    }

    fn position(status: &Status, position: f64) -> String {
        match status.phase {
            Phase::Playing | Phase::Paused => xml::hms(position),
            _ => xml::hms(0.0),
        }
    }

    /// AVTransport's evented variables, for LastChange.
    pub fn transport_variables(&self, status: &Status) -> Vec<(&'static str, String)> {
        let uri = self.uri.as_deref().map(unsigned).unwrap_or_default();
        let metadata = match &self.uri {
            Some(signed) if *signed != uri => {
                self.metadata.replace(&escape(signed), &escape(&uri)).replace(signed.as_str(), &uri)
            }
            _ => self.metadata.clone(),
        };
        vec![
            ("TransportState", self.transport_state(status).into()),
            ("TransportStatus", Self::transport_status(status).into()),
            ("TransportPlaySpeed", "1".into()),
            ("CurrentTransportActions", self.transport_actions(status)),
            ("PlaybackStorageMedium", if self.uri.is_some() { "NETWORK" } else { "NONE" }.into()),
            ("CurrentPlayMode", "NORMAL".into()),
            ("NumberOfTracks", if self.uri.is_some() { "1" } else { "0" }.into()),
            ("CurrentTrack", if self.uri.is_some() { "1" } else { "0" }.into()),
            ("CurrentMediaDuration", Self::duration(status)),
            ("CurrentTrackDuration", Self::duration(status)),
            ("AVTransportURI", uri.clone()),
            ("AVTransportURIMetaData", metadata.clone()),
            ("CurrentTrackURI", uri),
            ("CurrentTrackMetaData", metadata),
        ]
    }

    /// RenderingControl's evented variables, for LastChange (on channel Master).
    pub fn rendering_variables(&self) -> Vec<(&'static str, String)> {
        vec![("Volume", self.volume.to_string()), ("Mute", if self.mute { "1" } else { "0" }.into())]
    }

    /// ConnectionManager's evented variables.
    pub fn connection_variables() -> Vec<(&'static str, String)> {
        vec![
            ("SourceProtocolInfo", String::new()),
            ("SinkProtocolInfo", sink_protocol_info()),
            ("CurrentConnectionIDs", "0".into()),
        ]
    }

    /// Answers `call`; `position`: seconds into the media shown.
    pub fn action(
        &mut self,
        service: Service,
        call: &SoapCall,
        status: &Status,
        position: f64,
    ) -> Result<Reply, UpnpError> {
        if service != Service::ConnectionManager && call.arg("InstanceID").map(str::trim) != Some("0") {
            return Err(INVALID_INSTANCE);
        }
        if service == Service::RenderingControl && call.arg("Channel").map(str::trim) != Some("Master") {
            return Err(INVALID_ARGS);
        }
        let out = |pairs: Vec<(&'static str, String)>| Ok(Reply { out: pairs, command: None });
        let get = |variables: Vec<(&'static str, String)>, name: &str| {
            variables.into_iter().find(|(n, _)| *n == name).map(|(_, v)| v).unwrap_or_default()
        };
        match (service, call.action.as_str()) {
            (Service::AvTransport, "SetAVTransportURI") => {
                let uri = call.arg("CurrentURI").map(str::trim).filter(|u| !u.is_empty()).ok_or(INVALID_ARGS)?;
                if !is_web(uri) {
                    return Err(ILLEGAL_MIME_TYPE);
                }
                self.uri = Some(uri.to_string());
                self.metadata = call.arg("CurrentURIMetaData").unwrap_or_default().to_string();
                self.didl = xml::parse_didl(&self.metadata);
                self.didl.art = self.didl.art.take().filter(|art| is_web(art));
                // A new media stops the one being played; Play starts the new one.
                let busy = status.phase != Phase::Idle;
                Ok(if busy { Reply::command(Command::Stop) } else { Reply::default() })
            }
            (Service::AvTransport, "Play") => {
                let url = self.uri.clone().ok_or(NO_CONTENTS)?;
                Ok(match status.phase {
                    Phase::Idle => Reply::command(Command::Play { url, art: self.didl.art.clone(), start: 0.0 }),
                    Phase::Paused => Reply::command(Command::Resume),
                    Phase::Loading | Phase::Playing => Reply::default(),
                })
            }
            (Service::AvTransport, "Pause") => match status.phase {
                Phase::Playing if status.pausable() => Ok(Reply::command(Command::Pause)),
                Phase::Paused => Ok(Reply::default()),
                _ => Err(TRANSITION_NOT_AVAILABLE),
            },
            (Service::AvTransport, "Stop") => {
                Ok(if status.phase == Phase::Idle { Reply::default() } else { Reply::command(Command::Stop) })
            }
            (Service::AvTransport, "Seek") => {
                let unit = call.arg("Unit").map(str::trim).unwrap_or_default();
                if unit != "REL_TIME" && unit != "ABS_TIME" {
                    return Err(SEEK_MODE_NOT_SUPPORTED);
                }
                let to = call.arg("Target").and_then(xml::parse_hms).filter(|t| *t >= 0.0);
                let to = to.ok_or(ILLEGAL_SEEK_TARGET)?;
                if !status.seekable || !matches!(status.phase, Phase::Playing | Phase::Paused) {
                    return Err(TRANSITION_NOT_AVAILABLE);
                }
                if status.duration.is_some_and(|d| to > d) {
                    return Err(ILLEGAL_SEEK_TARGET);
                }
                Ok(Reply::command(Command::Seek(to)))
            }
            (Service::AvTransport, "GetTransportInfo") => out(vec![
                ("CurrentTransportState", self.transport_state(status).into()),
                ("CurrentTransportStatus", Self::transport_status(status).into()),
                ("CurrentSpeed", "1".into()),
            ]),
            (Service::AvTransport, "GetPositionInfo") => {
                let v = self.transport_variables(status);
                let at = Self::position(status, position);
                out(vec![
                    ("Track", get(v.clone(), "CurrentTrack")),
                    ("TrackDuration", get(v.clone(), "CurrentTrackDuration")),
                    ("TrackMetaData", get(v.clone(), "CurrentTrackMetaData")),
                    ("TrackURI", get(v, "CurrentTrackURI")),
                    ("RelTime", at.clone()),
                    ("AbsTime", at),
                    ("RelCount", i32::MAX.to_string()),
                    ("AbsCount", i32::MAX.to_string()),
                ])
            }
            (Service::AvTransport, "GetMediaInfo") => {
                let v = self.transport_variables(status);
                out(vec![
                    ("NrTracks", get(v.clone(), "NumberOfTracks")),
                    ("MediaDuration", get(v.clone(), "CurrentMediaDuration")),
                    ("CurrentURI", get(v.clone(), "AVTransportURI")),
                    ("CurrentURIMetaData", get(v.clone(), "AVTransportURIMetaData")),
                    ("NextURI", String::new()),
                    ("NextURIMetaData", String::new()),
                    ("PlayMedium", get(v, "PlaybackStorageMedium")),
                    ("RecordMedium", "NOT_IMPLEMENTED".into()),
                    ("WriteStatus", "NOT_IMPLEMENTED".into()),
                ])
            }
            (Service::AvTransport, "GetDeviceCapabilities") => out(vec![
                ("PlayMedia", "NONE,NETWORK".into()),
                ("RecMedia", "NOT_IMPLEMENTED".into()),
                ("RecQualityModes", "NOT_IMPLEMENTED".into()),
            ]),
            (Service::AvTransport, "GetTransportSettings") => {
                out(vec![("PlayMode", "NORMAL".into()), ("RecQualityMode", "NOT_IMPLEMENTED".into())])
            }
            (Service::AvTransport, "GetCurrentTransportActions") => {
                out(vec![("Actions", self.transport_actions(status))])
            }
            (Service::RenderingControl, "GetVolume") => out(vec![("CurrentVolume", self.volume.to_string())]),
            (Service::RenderingControl, "SetVolume") => {
                let volume = call.arg("DesiredVolume").and_then(|v| v.trim().parse::<u16>().ok());
                self.volume = volume.filter(|v| *v <= 100).ok_or(INVALID_ARGS)?;
                Ok(Reply::default())
            }
            (Service::RenderingControl, "GetMute") => {
                out(vec![("CurrentMute", if self.mute { "1" } else { "0" }.into())])
            }
            (Service::RenderingControl, "SetMute") => {
                self.mute = match call.arg("DesiredMute").map(str::trim) {
                    Some("1" | "true" | "yes") => true,
                    Some("0" | "false" | "no") => false,
                    _ => return Err(INVALID_ARGS),
                };
                Ok(Reply::default())
            }
            (Service::ConnectionManager, "GetProtocolInfo") => {
                let v = Self::connection_variables();
                out(vec![("Source", get(v.clone(), "SourceProtocolInfo")), ("Sink", get(v, "SinkProtocolInfo"))])
            }
            (Service::ConnectionManager, "GetCurrentConnectionIDs") => out(vec![("ConnectionIDs", "0".into())]),
            (Service::ConnectionManager, "GetCurrentConnectionInfo") => {
                if call.arg("ConnectionID").map(str::trim) != Some("0") {
                    return Err(INVALID_CONNECTION);
                }
                out(vec![
                    ("RcsID", "0".into()),
                    ("AVTransportID", "0".into()),
                    ("ProtocolInfo", String::new()),
                    ("PeerConnectionManager", String::new()),
                    ("PeerConnectionID", "-1".into()),
                    ("Direction", "Input".into()),
                    ("Status", "OK".into()),
                ])
            }
            _ => Err(INVALID_ACTION),
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::description::out_arguments;
    use crate::player::Kind;

    fn call(action: &str, args: &[(&str, &str)]) -> SoapCall {
        let mut all = vec![("InstanceID".to_string(), "0".to_string())];
        all.extend(args.iter().map(|(n, v)| (n.to_string(), v.to_string())));
        SoapCall { action: action.into(), args: all }
    }

    fn status(phase: Phase, kind: Option<Kind>, duration: Option<f64>) -> Status {
        let seekable = kind == Some(Kind::Video) && duration.is_some();
        Status { seq: 0, phase, kind, duration, seekable, error: None }
    }

    fn avt(r: &mut Renderer, c: &SoapCall, s: &Status) -> Result<Reply, UpnpError> {
        r.action(Service::AvTransport, c, s, 12.4)
    }

    #[test]
    fn only_web_media_from_the_network() {
        let mut r = Renderer::default();
        let idle = status(Phase::Idle, None, None);
        for uri in ["file:///data/options.json", "/data/options.json", "ftp://host/x.mp4", "concat:a|b", "udp://x:1"] {
            let set = call("SetAVTransportURI", &[("CurrentURI", uri), ("CurrentURIMetaData", "")]);
            assert_eq!(avt(&mut r, &set, &idle), Err(ILLEGAL_MIME_TYPE), "{uri}");
        }
        assert_eq!(r.transport_state(&idle), "NO_MEDIA_PRESENT");
        let didl = r#"<DIDL-Lite><item><upnp:albumArtURI>file:///etc/passwd</upnp:albumArtURI></item></DIDL-Lite>"#;
        let set = call("SetAVTransportURI", &[("CurrentURI", "HTTPS://ha/a.mp3"), ("CurrentURIMetaData", didl)]);
        assert_eq!(avt(&mut r, &set, &idle), Ok(Reply::default()));
        let play = avt(&mut r, &call("Play", &[("Speed", "1")]), &idle).unwrap();
        assert_eq!(play.command, Some(Command::Play { url: "HTTPS://ha/a.mp3".into(), art: None, start: 0.0 }));
    }

    #[test]
    fn the_signature_stays_with_ffmpeg() {
        let mut r = Renderer::default();
        let idle = status(Phase::Idle, None, None);
        let signed = "http://ha:8123/media/v.mp4?authSig=secret.token&x=1";
        let didl = format!("<DIDL-Lite><item><res>{}</res></item></DIDL-Lite>", escape(signed));
        let set = call("SetAVTransportURI", &[("CurrentURI", signed), ("CurrentURIMetaData", &didl)]);
        avt(&mut r, &set, &idle).unwrap();
        let told: String = r.transport_variables(&idle).into_iter().map(|(_, v)| v).collect();
        assert!(!told.contains("secret"), "{told}");
        assert!(told.contains("http://ha:8123/media/v.mp4?x=1"));
        let info = avt(&mut r, &call("GetMediaInfo", &[]), &idle).unwrap();
        assert!(info.out.iter().all(|(_, v)| !v.contains("secret")));
        let play = avt(&mut r, &call("Play", &[("Speed", "1")]), &idle).unwrap();
        assert!(matches!(play.command, Some(Command::Play { url, .. }) if url == signed), "ffmpeg gets it whole");
        assert_eq!(unsigned("http://a/b?authSig=x"), "http://a/b");
        assert_eq!(unsigned("http://a/b"), "http://a/b");
    }

    #[test]
    fn set_play_pause_seek_stop() {
        let mut r = Renderer::default();
        let idle = status(Phase::Idle, None, None);
        assert_eq!(r.transport_state(&idle), "NO_MEDIA_PRESENT");
        assert_eq!(r.transport_actions(&idle), "Stop");
        assert_eq!(avt(&mut r, &call("Play", &[("Speed", "1")]), &idle), Err(NO_CONTENTS));
        assert_eq!(avt(&mut r, &call("Stop", &[]), &idle), Ok(Reply::default()));

        let didl = r#"<DIDL-Lite><item><dc:title>Clip</dc:title><upnp:albumArtURI>http://ha/a.jpg</upnp:albumArtURI></item></DIDL-Lite>"#;
        let set = call("SetAVTransportURI", &[("CurrentURI", "http://ha/v.mp4"), ("CurrentURIMetaData", didl)]);
        assert_eq!(avt(&mut r, &set, &idle), Ok(Reply::default()));
        assert_eq!((r.transport_state(&idle), r.title()), ("STOPPED", Some("Clip")));
        assert_eq!(r.transport_actions(&idle), "Play,Stop");
        let play = avt(&mut r, &call("Play", &[("Speed", "1")]), &idle).unwrap();
        let expected = Command::Play { url: "http://ha/v.mp4".into(), art: Some("http://ha/a.jpg".into()), start: 0.0 };
        assert_eq!(play.command, Some(expected));

        let loading = status(Phase::Loading, None, None);
        assert_eq!((r.transport_state(&loading), r.transport_actions(&loading).as_str()), ("TRANSITIONING", "Stop"));
        let playing = status(Phase::Playing, Some(Kind::Video), Some(60.0));
        assert_eq!(r.transport_actions(&playing), "Pause,Stop,Seek");
        assert_eq!(avt(&mut r, &call("Play", &[("Speed", "1")]), &playing).unwrap().command, None);
        assert_eq!(avt(&mut r, &call("Pause", &[]), &playing).unwrap().command, Some(Command::Pause));
        let seek = call("Seek", &[("Unit", "REL_TIME"), ("Target", "0:00:30")]);
        assert_eq!(avt(&mut r, &seek, &playing).unwrap().command, Some(Command::Seek(30.0)));
        let far = call("Seek", &[("Unit", "REL_TIME"), ("Target", "0:02:00")]);
        assert_eq!(avt(&mut r, &far, &playing), Err(ILLEGAL_SEEK_TARGET));
        let frames = call("Seek", &[("Unit", "FRAME"), ("Target", "12")]);
        assert_eq!(avt(&mut r, &frames, &playing), Err(SEEK_MODE_NOT_SUPPORTED));

        let paused = status(Phase::Paused, Some(Kind::Video), Some(60.0));
        assert_eq!(r.transport_actions(&paused), "Play,Stop,Seek");
        assert_eq!(avt(&mut r, &call("Play", &[("Speed", "1")]), &paused).unwrap().command, Some(Command::Resume));
        let position = avt(&mut r, &call("GetPositionInfo", &[]), &paused).unwrap();
        assert_eq!(position.out[1], ("TrackDuration", "0:01:00".into()));
        assert_eq!(position.out[4], ("RelTime", "0:00:12".into()));
        assert_eq!(avt(&mut r, &call("Stop", &[]), &paused).unwrap().command, Some(Command::Stop));

        // A new media while one plays stops it.
        let next = call("SetAVTransportURI", &[("CurrentURI", "http://ha/b.png"), ("CurrentURIMetaData", "")]);
        assert_eq!(avt(&mut r, &next, &playing).unwrap().command, Some(Command::Stop));
        assert_eq!(r.title(), None);
    }

    #[test]
    fn pictures_do_not_pause_and_live_streams_do_not_seek() {
        let mut r = Renderer::default();
        let set = call("SetAVTransportURI", &[("CurrentURI", "http://ha/p.png"), ("CurrentURIMetaData", "")]);
        avt(&mut r, &set, &status(Phase::Idle, None, None)).unwrap();
        let picture = status(Phase::Playing, Some(Kind::Still), None);
        assert_eq!(r.transport_actions(&picture), "Stop");
        assert_eq!(avt(&mut r, &call("Pause", &[]), &picture), Err(TRANSITION_NOT_AVAILABLE));
        let live = status(Phase::Playing, Some(Kind::Video), None);
        assert_eq!(r.transport_actions(&live), "Pause,Stop");
        let seek = call("Seek", &[("Unit", "REL_TIME"), ("Target", "0:00:30")]);
        assert_eq!(avt(&mut r, &seek, &live), Err(TRANSITION_NOT_AVAILABLE));
        let info = avt(&mut r, &call("GetMediaInfo", &[]), &live).unwrap();
        assert_eq!(info.out[1], ("MediaDuration", "NOT_IMPLEMENTED".into()));
        let failed = Status { error: Some("bad".into()), ..status(Phase::Idle, None, None) };
        let transport = avt(&mut r, &call("GetTransportInfo", &[]), &failed).unwrap();
        assert_eq!(transport.out[1], ("CurrentTransportStatus", "ERROR_OCCURRED".into()));
    }

    #[test]
    fn volume_and_mute_are_kept_and_bad_calls_refused() {
        let mut r = Renderer::default();
        let idle = status(Phase::Idle, None, None);
        let rc = |r: &mut Renderer, c: SoapCall| r.action(Service::RenderingControl, &c, &idle, 0.0);
        let master = [("Channel", "Master")];
        assert!(rc(&mut r, call("SetVolume", &[("Channel", "Master"), ("DesiredVolume", "30")])).is_ok());
        assert_eq!(rc(&mut r, call("GetVolume", &master)).unwrap().out, [("CurrentVolume", "30".into())]);
        assert_eq!(
            rc(&mut r, call("SetVolume", &[("Channel", "Master"), ("DesiredVolume", "101")])),
            Err(INVALID_ARGS)
        );
        assert!(rc(&mut r, call("SetMute", &[("Channel", "Master"), ("DesiredMute", "1")])).is_ok());
        assert_eq!(r.rendering_variables()[1], ("Mute", "1".into()));
        assert_eq!(rc(&mut r, call("GetVolume", &[("Channel", "LF")])), Err(INVALID_ARGS));
        let wrong = SoapCall { action: "Stop".into(), args: vec![("InstanceID".into(), "1".into())] };
        assert_eq!(avt(&mut r, &wrong, &idle), Err(INVALID_INSTANCE));
        assert_eq!(avt(&mut r, &call("Next", &[]), &idle), Err(INVALID_ACTION));
        let cm = SoapCall { action: "GetProtocolInfo".into(), args: vec![] };
        let sink = r.action(Service::ConnectionManager, &cm, &idle, 0.0).unwrap().out;
        assert!(sink[1].1.starts_with("http-get:*:video/mp4:*,") && sink[1].1.contains("image/png"));
    }

    #[test]
    fn answers_follow_the_description() {
        let mut r = Renderer::default();
        let s = status(Phase::Playing, Some(Kind::Video), Some(10.0));
        let set = call("SetAVTransportURI", &[("CurrentURI", "http://ha/v.mp4"), ("CurrentURIMetaData", "")]);
        avt(&mut r, &set, &status(Phase::Idle, None, None)).unwrap();
        for service in Service::ALL {
            let names: &[&str] = match service {
                Service::AvTransport => &[
                    "GetMediaInfo",
                    "GetTransportInfo",
                    "GetPositionInfo",
                    "GetDeviceCapabilities",
                    "GetTransportSettings",
                    "GetCurrentTransportActions",
                ],
                Service::RenderingControl => &["GetVolume", "GetMute"],
                Service::ConnectionManager => &["GetProtocolInfo", "GetCurrentConnectionIDs"],
            };
            for name in names {
                let mut c = call(name, &[("Channel", "Master")]);
                if service == Service::ConnectionManager {
                    c.args.clear();
                }
                let reply = r.action(service, &c, &s, 1.0).unwrap();
                let order: Vec<&str> = reply.out.iter().map(|(n, _)| *n).collect();
                assert_eq!(order, out_arguments(service, name).unwrap(), "{name}");
            }
        }
    }
}
