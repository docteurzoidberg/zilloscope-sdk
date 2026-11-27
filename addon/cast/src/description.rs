//! UPnP descriptions of the renderer: the device (MediaRenderer:1) and its three services (AVTransport,
//! RenderingControl, ConnectionManager, version 1), with only the actions it answers. async_upnp_client, used by Home
//! Assistant's dlna_dmr, derives what it offers from them: no Next or Previous, no presets, seeking by REL_TIME.

use crate::xml::escape;

pub const DEVICE_TYPE: &str = "urn:schemas-upnp-org:device:MediaRenderer:1";
pub const DESCRIPTION_PATH: &str = "/description.xml";

#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub enum Service {
    AvTransport,
    RenderingControl,
    ConnectionManager,
}

impl Service {
    pub const ALL: [Service; 3] = [Service::AvTransport, Service::RenderingControl, Service::ConnectionManager];

    pub fn name(self) -> &'static str {
        match self {
            Service::AvTransport => "AVTransport",
            Service::RenderingControl => "RenderingControl",
            Service::ConnectionManager => "ConnectionManager",
        }
    }

    pub fn from_name(name: &str) -> Option<Self> {
        Self::ALL.into_iter().find(|s| s.name() == name)
    }

    pub fn urn(self) -> String {
        format!("urn:schemas-upnp-org:service:{}:1", self.name())
    }

    pub fn id(self) -> String {
        format!("urn:upnp-org:serviceId:{}", self.name())
    }

    pub fn scpd_path(self) -> String {
        format!("/{}/scpd.xml", self.name())
    }

    pub fn control_path(self) -> String {
        format!("/{}/control", self.name())
    }

    pub fn event_path(self) -> String {
        format!("/{}/event", self.name())
    }
}

/// The device description, served at DESCRIPTION_PATH.
pub fn device(name: &str, udn: &str) -> String {
    let services: String = Service::ALL
        .iter()
        .map(|s| {
            format!(
                "<service><serviceType>{}</serviceType><serviceId>{}</serviceId><SCPDURL>{}</SCPDURL>\
                 <controlURL>{}</controlURL><eventSubURL>{}</eventSubURL></service>",
                s.urn(),
                s.id(),
                s.scpd_path(),
                s.control_path(),
                s.event_path()
            )
        })
        .collect();
    format!(
        r#"<?xml version="1.0" encoding="utf-8"?>
<root xmlns="urn:schemas-upnp-org:device-1-0" xmlns:dlna="urn:schemas-dlna-org:device-1-0"><specVersion><major>1</major><minor>0</minor></specVersion><device><deviceType>{DEVICE_TYPE}</deviceType><friendlyName>{}</friendlyName><manufacturer>Megazillo</manufacturer><modelDescription>192 x 64 LED display: video and pictures, no sound</modelDescription><modelName>Megazillo cast</modelName><modelNumber>{}</modelNumber><UDN>{}</UDN><dlna:X_DLNADOC>DMR-1.50</dlna:X_DLNADOC><serviceList>{services}</serviceList></device></root>"#,
        escape(name),
        env!("CARGO_PKG_VERSION"),
        escape(udn)
    )
}

struct Variable {
    name: &'static str,
    data_type: &'static str,
    /// Evented by itself (not through LastChange).
    events: bool,
    allowed: &'static [&'static str],
    range: Option<(i32, i32)>,
}

const fn var(name: &'static str, data_type: &'static str) -> Variable {
    Variable { name, data_type, events: false, allowed: &[], range: None }
}

const fn listed(name: &'static str, allowed: &'static [&'static str]) -> Variable {
    Variable { name, data_type: "string", events: false, allowed, range: None }
}

const fn evented(name: &'static str) -> Variable {
    Variable { name, data_type: "string", events: true, allowed: &[], range: None }
}

/// (argument, out, related state variable)
type Argument = (&'static str, bool, &'static str);

const INSTANCE: Argument = ("InstanceID", false, "A_ARG_TYPE_InstanceID");
const CHANNEL: Argument = ("Channel", false, "A_ARG_TYPE_Channel");

const AVT_VARIABLES: &[Variable] = &[
    listed("TransportState", &["STOPPED", "PLAYING", "PAUSED_PLAYBACK", "TRANSITIONING", "NO_MEDIA_PRESENT"]),
    listed("TransportStatus", &["OK", "ERROR_OCCURRED"]),
    listed("TransportPlaySpeed", &["1"]),
    listed("PlaybackStorageMedium", &["NONE", "NETWORK"]),
    listed("RecordStorageMedium", &["NOT_IMPLEMENTED"]),
    var("PossiblePlaybackStorageMedia", "string"),
    var("PossibleRecordStorageMedia", "string"),
    var("PossibleRecordQualityModes", "string"),
    listed("RecordMediumWriteStatus", &["NOT_IMPLEMENTED"]),
    listed("CurrentRecordQualityMode", &["NOT_IMPLEMENTED"]),
    listed("CurrentPlayMode", &["NORMAL"]),
    Variable { range: Some((0, 1)), ..var("NumberOfTracks", "ui4") },
    Variable { range: Some((0, 1)), ..var("CurrentTrack", "ui4") },
    var("CurrentTrackDuration", "string"),
    var("CurrentMediaDuration", "string"),
    var("CurrentTrackMetaData", "string"),
    var("CurrentTrackURI", "string"),
    var("AVTransportURI", "string"),
    var("AVTransportURIMetaData", "string"),
    var("NextAVTransportURI", "string"),
    var("NextAVTransportURIMetaData", "string"),
    var("RelativeTimePosition", "string"),
    var("AbsoluteTimePosition", "string"),
    var("RelativeCounterPosition", "i4"),
    var("AbsoluteCounterPosition", "i4"),
    var("CurrentTransportActions", "string"),
    evented("LastChange"),
    listed("A_ARG_TYPE_SeekMode", &["REL_TIME", "ABS_TIME"]),
    var("A_ARG_TYPE_SeekTarget", "string"),
    var("A_ARG_TYPE_InstanceID", "ui4"),
];

const AVT_ACTIONS: &[(&str, &[Argument])] = &[
    (
        "SetAVTransportURI",
        &[INSTANCE, ("CurrentURI", false, "AVTransportURI"), ("CurrentURIMetaData", false, "AVTransportURIMetaData")],
    ),
    (
        "GetMediaInfo",
        &[
            INSTANCE,
            ("NrTracks", true, "NumberOfTracks"),
            ("MediaDuration", true, "CurrentMediaDuration"),
            ("CurrentURI", true, "AVTransportURI"),
            ("CurrentURIMetaData", true, "AVTransportURIMetaData"),
            ("NextURI", true, "NextAVTransportURI"),
            ("NextURIMetaData", true, "NextAVTransportURIMetaData"),
            ("PlayMedium", true, "PlaybackStorageMedium"),
            ("RecordMedium", true, "RecordStorageMedium"),
            ("WriteStatus", true, "RecordMediumWriteStatus"),
        ],
    ),
    (
        "GetTransportInfo",
        &[
            INSTANCE,
            ("CurrentTransportState", true, "TransportState"),
            ("CurrentTransportStatus", true, "TransportStatus"),
            ("CurrentSpeed", true, "TransportPlaySpeed"),
        ],
    ),
    (
        "GetPositionInfo",
        &[
            INSTANCE,
            ("Track", true, "CurrentTrack"),
            ("TrackDuration", true, "CurrentTrackDuration"),
            ("TrackMetaData", true, "CurrentTrackMetaData"),
            ("TrackURI", true, "CurrentTrackURI"),
            ("RelTime", true, "RelativeTimePosition"),
            ("AbsTime", true, "AbsoluteTimePosition"),
            ("RelCount", true, "RelativeCounterPosition"),
            ("AbsCount", true, "AbsoluteCounterPosition"),
        ],
    ),
    (
        "GetDeviceCapabilities",
        &[
            INSTANCE,
            ("PlayMedia", true, "PossiblePlaybackStorageMedia"),
            ("RecMedia", true, "PossibleRecordStorageMedia"),
            ("RecQualityModes", true, "PossibleRecordQualityModes"),
        ],
    ),
    (
        "GetTransportSettings",
        &[INSTANCE, ("PlayMode", true, "CurrentPlayMode"), ("RecQualityMode", true, "CurrentRecordQualityMode")],
    ),
    ("GetCurrentTransportActions", &[INSTANCE, ("Actions", true, "CurrentTransportActions")]),
    ("Stop", &[INSTANCE]),
    ("Play", &[INSTANCE, ("Speed", false, "TransportPlaySpeed")]),
    ("Pause", &[INSTANCE]),
    ("Seek", &[INSTANCE, ("Unit", false, "A_ARG_TYPE_SeekMode"), ("Target", false, "A_ARG_TYPE_SeekTarget")]),
];

const RC_VARIABLES: &[Variable] = &[
    evented("LastChange"),
    Variable { range: Some((0, 100)), ..var("Volume", "ui2") },
    var("Mute", "boolean"),
    listed("A_ARG_TYPE_Channel", &["Master"]),
    var("A_ARG_TYPE_InstanceID", "ui4"),
];

const RC_ACTIONS: &[(&str, &[Argument])] = &[
    ("GetVolume", &[INSTANCE, CHANNEL, ("CurrentVolume", true, "Volume")]),
    ("SetVolume", &[INSTANCE, CHANNEL, ("DesiredVolume", false, "Volume")]),
    ("GetMute", &[INSTANCE, CHANNEL, ("CurrentMute", true, "Mute")]),
    ("SetMute", &[INSTANCE, CHANNEL, ("DesiredMute", false, "Mute")]),
];

const CM_VARIABLES: &[Variable] = &[
    evented("SourceProtocolInfo"),
    evented("SinkProtocolInfo"),
    evented("CurrentConnectionIDs"),
    listed(
        "A_ARG_TYPE_ConnectionStatus",
        &["OK", "ContentFormatMismatch", "InsufficientBandwidth", "UnreliableChannel", "Unknown"],
    ),
    var("A_ARG_TYPE_ConnectionManager", "string"),
    listed("A_ARG_TYPE_Direction", &["Input", "Output"]),
    var("A_ARG_TYPE_ProtocolInfo", "string"),
    var("A_ARG_TYPE_ConnectionID", "i4"),
    var("A_ARG_TYPE_AVTransportID", "i4"),
    var("A_ARG_TYPE_RcsID", "i4"),
];

const CM_ACTIONS: &[(&str, &[Argument])] = &[
    ("GetProtocolInfo", &[("Source", true, "SourceProtocolInfo"), ("Sink", true, "SinkProtocolInfo")]),
    ("GetCurrentConnectionIDs", &[("ConnectionIDs", true, "CurrentConnectionIDs")]),
    (
        "GetCurrentConnectionInfo",
        &[
            ("ConnectionID", false, "A_ARG_TYPE_ConnectionID"),
            ("RcsID", true, "A_ARG_TYPE_RcsID"),
            ("AVTransportID", true, "A_ARG_TYPE_AVTransportID"),
            ("ProtocolInfo", true, "A_ARG_TYPE_ProtocolInfo"),
            ("PeerConnectionManager", true, "A_ARG_TYPE_ConnectionManager"),
            ("PeerConnectionID", true, "A_ARG_TYPE_ConnectionID"),
            ("Direction", true, "A_ARG_TYPE_Direction"),
            ("Status", true, "A_ARG_TYPE_ConnectionStatus"),
        ],
    ),
];

fn tables(service: Service) -> (&'static [Variable], &'static [(&'static str, &'static [Argument])]) {
    match service {
        Service::AvTransport => (AVT_VARIABLES, AVT_ACTIONS),
        Service::RenderingControl => (RC_VARIABLES, RC_ACTIONS),
        Service::ConnectionManager => (CM_VARIABLES, CM_ACTIONS),
    }
}

/// The out arguments of `action`, in their order (answers follow it).
#[cfg(test)]
pub fn out_arguments(service: Service, action: &str) -> Option<Vec<&'static str>> {
    let (_, actions) = tables(service);
    let (_, arguments) = actions.iter().find(|(name, _)| *name == action)?;
    Some(arguments.iter().filter(|(_, out, _)| *out).map(|(name, _, _)| *name).collect())
}

/// The service description (SCPD) of `service`.
pub fn scpd(service: Service) -> String {
    let (variables, actions) = tables(service);
    let mut out = String::from(
        r#"<?xml version="1.0" encoding="utf-8"?>
<scpd xmlns="urn:schemas-upnp-org:service-1-0"><specVersion><major>1</major><minor>0</minor></specVersion><actionList>"#,
    );
    for (name, arguments) in actions {
        out.push_str(&format!("<action><name>{name}</name><argumentList>"));
        for (argument, is_out, related) in *arguments {
            let direction = if *is_out { "out" } else { "in" };
            out.push_str(&format!(
                "<argument><name>{argument}</name><direction>{direction}</direction>\
                 <relatedStateVariable>{related}</relatedStateVariable></argument>"
            ));
        }
        out.push_str("</argumentList></action>");
    }
    out.push_str("</actionList><serviceStateTable>");
    for v in variables {
        let events = if v.events { "yes" } else { "no" };
        out.push_str(&format!(
            r#"<stateVariable sendEvents="{events}"><name>{}</name><dataType>{}</dataType>"#,
            v.name, v.data_type
        ));
        if !v.allowed.is_empty() {
            out.push_str("<allowedValueList>");
            for value in v.allowed {
                out.push_str(&format!("<allowedValue>{value}</allowedValue>"));
            }
            out.push_str("</allowedValueList>");
        }
        if let Some((min, max)) = v.range {
            out.push_str(&format!(
                "<allowedValueRange><minimum>{min}</minimum><maximum>{max}</maximum><step>1</step></allowedValueRange>"
            ));
        }
        out.push_str("</stateVariable>");
    }
    out.push_str("</serviceStateTable></scpd>");
    out
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::xml;

    #[test]
    fn every_argument_has_its_state_variable() {
        for service in Service::ALL {
            let (variables, actions) = tables(service);
            for (action, arguments) in actions {
                for (argument, _, related) in *arguments {
                    assert!(
                        variables.iter().any(|v| v.name == *related),
                        "{}: {action}/{argument} -> {related}",
                        service.name()
                    );
                }
            }
            let scpd = xml::parse(&scpd(service)).unwrap();
            assert_eq!(scpd.name, "scpd");
            assert_eq!(scpd.child("actionList").unwrap().children.len(), actions.len());
        }
        assert_eq!(
            out_arguments(Service::AvTransport, "GetTransportInfo").unwrap(),
            ["CurrentTransportState", "CurrentTransportStatus", "CurrentSpeed"]
        );
        assert!(out_arguments(Service::AvTransport, "Next").is_none());
    }

    #[test]
    fn the_device_lists_the_three_services() {
        let root = xml::parse(&device("Salon & co", "uuid:1234")).unwrap();
        let device = root.child("device").unwrap();
        assert_eq!(device.child("friendlyName").unwrap().text, "Salon & co");
        assert_eq!(device.child("deviceType").unwrap().text, DEVICE_TYPE);
        let services = &device.child("serviceList").unwrap().children;
        let ids: Vec<&str> = services.iter().map(|s| s.child("serviceId").unwrap().text.as_str()).collect();
        assert_eq!(
            ids,
            [
                "urn:upnp-org:serviceId:AVTransport",
                "urn:upnp-org:serviceId:RenderingControl",
                "urn:upnp-org:serviceId:ConnectionManager"
            ]
        );
    }
}
