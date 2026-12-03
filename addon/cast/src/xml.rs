//! The little XML the renderer needs: escaping, a small reader for SOAP requests and DIDL-Lite metadata (elements,
//! attributes, text, entities, CDATA; namespace prefixes are dropped), and UPnP times (H:MM:SS).

/// `text` with the five XML special characters escaped, for text and attribute values.
pub fn escape(text: &str) -> String {
    let mut out = String::with_capacity(text.len());
    for c in text.chars() {
        match c {
            '&' => out.push_str("&amp;"),
            '<' => out.push_str("&lt;"),
            '>' => out.push_str("&gt;"),
            '"' => out.push_str("&quot;"),
            '\'' => out.push_str("&apos;"),
            _ => out.push(c),
        }
    }
    out
}

#[derive(Debug, Default, PartialEq)]
pub struct Element {
    /// Local name, without its namespace prefix.
    pub name: String,
    pub attributes: Vec<(String, String)>,
    pub children: Vec<Element>,
    /// The text directly inside, pieces joined.
    pub text: String,
}

impl Element {
    pub fn child(&self, name: &str) -> Option<&Element> {
        self.children.iter().find(|c| c.name == name)
    }

    /// The first element named `name` at any depth, this one included.
    pub fn find(&self, name: &str) -> Option<&Element> {
        if self.name == name {
            return Some(self);
        }
        self.children.iter().find_map(|c| c.find(name))
    }

    #[cfg(test)]
    pub fn attribute(&self, name: &str) -> Option<&str> {
        self.attributes.iter().find(|(n, _)| n == name).map(|(_, v)| v.as_str())
    }
}

fn local(name: &str) -> &str {
    name.rsplit_once(':').map_or(name, |(_, local)| local)
}

fn entity(name: &str) -> Option<char> {
    match name {
        "amp" => Some('&'),
        "lt" => Some('<'),
        "gt" => Some('>'),
        "quot" => Some('"'),
        "apos" => Some('\''),
        _ => {
            let code = match name.strip_prefix("#x").or(name.strip_prefix("#X")) {
                Some(hex) => u32::from_str_radix(hex, 16).ok(),
                None => name.strip_prefix('#').and_then(|d| d.parse().ok()),
            };
            code.and_then(char::from_u32)
        }
    }
}

/// Text with its entities replaced. Lenient: a '&' that starts no known entity stays as it is (apps do not all escape
/// their metadata well).
fn unescape(text: &str) -> Result<String, String> {
    let mut out = String::with_capacity(text.len());
    let mut rest = text;
    while let Some(at) = rest.find('&') {
        out.push_str(&rest[..at]);
        rest = &rest[at..];
        let name = rest[1..].find(';').filter(|end| *end <= 10).map(|end| &rest[1..=end]);
        match name.and_then(entity) {
            Some(c) => {
                out.push(c);
                rest = &rest[name.unwrap().len() + 2..];
            }
            None => {
                out.push('&');
                rest = &rest[1..];
            }
        }
    }
    out.push_str(rest);
    Ok(out)
}

/// Elements nested in one another, at most: SOAP and DIDL-Lite use a few levels. Deeper is refused, so that a
/// crafted document cannot exhaust the stack (the tree is searched and freed recursively).
pub const MAX_DEPTH: usize = 32;

/// The root element of a document.
pub fn parse(document: &str) -> Result<Element, String> {
    let mut stack: Vec<Element> = vec![Element::default()]; // a holder for the root
    let mut rest = document;
    while !rest.is_empty() {
        let Some(open) = rest.find('<') else {
            append_text(&mut stack, rest)?;
            break;
        };
        append_text(&mut stack, &rest[..open])?;
        rest = &rest[open..];
        if let Some(after) = rest.strip_prefix("<!--") {
            rest = &after[after.find("-->").ok_or("unclosed comment")? + 3..];
        } else if let Some(after) = rest.strip_prefix("<![CDATA[") {
            let end = after.find("]]>").ok_or("unclosed CDATA")?;
            if stack.len() > 1 {
                stack.last_mut().unwrap().text.push_str(&after[..end]);
            }
            rest = &after[end + 3..];
        } else if rest.starts_with("<?") || rest.starts_with("<!") {
            rest = &rest[rest.find('>').ok_or("unclosed declaration")? + 1..];
        } else if let Some(after) = rest.strip_prefix("</") {
            let end = after.find('>').ok_or("unclosed end tag")?;
            let name = local(after[..end].trim());
            let element = stack.pop().filter(|_| !stack.is_empty()).ok_or("end tag without start")?;
            if element.name != name {
                return Err(format!("</{name}> closes <{}>", element.name));
            }
            stack.last_mut().unwrap().children.push(element);
            rest = &after[end + 1..];
        } else {
            let end = tag_end(rest).ok_or("unclosed tag")?;
            let inner = &rest[1..end];
            let (inner, empty) = match inner.strip_suffix('/') {
                Some(inner) => (inner, true),
                None => (inner, false),
            };
            let element = start_tag(inner)?;
            if stack.len() > MAX_DEPTH {
                return Err(format!("elements nested deeper than {MAX_DEPTH}"));
            }
            if empty {
                stack.last_mut().unwrap().children.push(element);
            } else {
                stack.push(element);
            }
            rest = &rest[end + 1..];
        }
    }
    if stack.len() != 1 {
        return Err(format!("<{}> not closed", stack.last().unwrap().name));
    }
    stack.pop().unwrap().children.into_iter().next().ok_or("no element".into())
}

fn append_text(stack: &mut [Element], text: &str) -> Result<(), String> {
    if stack.len() > 1 {
        stack.last_mut().unwrap().text.push_str(&unescape(text)?);
    }
    Ok(())
}

/// The index of the '>' that ends the tag at the start of `text`, quotes skipped.
fn tag_end(text: &str) -> Option<usize> {
    let mut quote = None;
    for (i, c) in text.char_indices() {
        match (quote, c) {
            (None, '"' | '\'') => quote = Some(c),
            (Some(q), c) if c == q => quote = None,
            (None, '>') => return Some(i),
            _ => {}
        }
    }
    None
}

fn start_tag(inner: &str) -> Result<Element, String> {
    let inner = inner.trim();
    let name_end = inner.find(char::is_whitespace).unwrap_or(inner.len());
    let mut element = Element { name: local(&inner[..name_end]).to_string(), ..Default::default() };
    let mut rest = inner[name_end..].trim_start();
    while !rest.is_empty() {
        let eq = rest.find('=').ok_or(format!("attribute without value in <{}>", element.name))?;
        let name = rest[..eq].trim();
        let value = rest[eq + 1..].trim_start();
        let quote = value.chars().next().filter(|c| *c == '"' || *c == '\'').ok_or("unquoted attribute")?;
        let end = value[1..].find(quote).ok_or("unclosed attribute")? + 1;
        if !name.starts_with("xmlns") {
            element.attributes.push((local(name).to_string(), unescape(&value[1..end])?));
        }
        rest = value[end + 1..].trim_start();
    }
    Ok(element)
}

/// A SOAP action request: its name and arguments, in order.
#[derive(Debug, PartialEq)]
pub struct SoapCall {
    pub action: String,
    pub args: Vec<(String, String)>,
}

impl SoapCall {
    pub fn arg(&self, name: &str) -> Option<&str> {
        self.args.iter().find(|(n, _)| n == name).map(|(_, v)| v.as_str())
    }
}

pub fn parse_soap(body: &str) -> Result<SoapCall, String> {
    let envelope = parse(body)?;
    let call = envelope.child("Body").and_then(|b| b.children.first()).ok_or("no action in the SOAP body")?;
    Ok(SoapCall {
        action: call.name.clone(),
        args: call.children.iter().map(|a| (a.name.clone(), a.text.clone())).collect(),
    })
}

/// What the renderer uses of an item's DIDL-Lite metadata.
#[derive(Debug, Default, Clone, PartialEq)]
pub struct Didl {
    pub title: Option<String>,
    /// upnp:class, such as object.item.audioItem.musicTrack.
    pub class: Option<String>,
    /// upnp:albumArtURI: the cover of an audio item.
    pub art: Option<String>,
}

/// The first item of `metadata`; empty for no or unreadable metadata (it is optional).
pub fn parse_didl(metadata: &str) -> Didl {
    let Ok(root) = parse(metadata) else { return Didl::default() };
    let Some(item) = root.find("item").or(root.find("container")) else { return Didl::default() };
    let text = |name: &str| item.child(name).map(|e| e.text.trim().to_string()).filter(|t| !t.is_empty());
    Didl { title: text("title"), class: text("class"), art: text("albumArtURI") }
}

/// Seconds as a UPnP time, H:MM:SS.
pub fn hms(seconds: f64) -> String {
    let total = seconds.max(0.0).round() as u64;
    format!("{}:{:02}:{:02}", total / 3600, total / 60 % 60, total % 60)
}

/// A UPnP time ([-]H+:MM:SS[.F+] or [-]H+:MM:SS[.F0/F1]) in seconds.
pub fn parse_hms(text: &str) -> Option<f64> {
    let text = text.trim();
    let (sign, text) = match text.strip_prefix('-') {
        Some(rest) => (-1.0, rest),
        None => (1.0, text.strip_prefix('+').unwrap_or(text)),
    };
    let mut parts = text.split(':');
    let (h, m, s) = (parts.next()?, parts.next()?, parts.next()?);
    if parts.next().is_some() {
        return None;
    }
    let (s, fraction) = s.split_once('.').unwrap_or((s, ""));
    let mut seconds = h.parse::<u64>().ok()? as f64 * 3600.0 + m.parse::<u64>().ok()? as f64 * 60.0;
    seconds += s.parse::<u64>().ok()? as f64;
    if !fraction.is_empty() {
        seconds += match fraction.split_once('/') {
            Some((n, d)) => n.parse::<f64>().ok()? / d.parse::<f64>().ok().filter(|d| *d > 0.0)?,
            None => format!("0.{fraction}").parse::<f64>().ok()?,
        };
    }
    Some(sign * seconds)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_soap_request_as_async_upnp_client_sends_it() {
        let body = r#"<?xml version="1.0"?>
<s:Envelope xmlns:s="http://schemas.xmlsoap.org/soap/envelope/" s:encodingStyle="http://schemas.xmlsoap.org/soap/encoding/"><s:Body><u:SetAVTransportURI xmlns:u="urn:schemas-upnp-org:service:AVTransport:1"><InstanceID>0</InstanceID><CurrentURI>http://ha.local:8123/media/a.mp4?authSig=x&amp;y=1</CurrentURI><CurrentURIMetaData>&lt;DIDL-Lite xmlns="urn:schemas-upnp-org:metadata-1-0/DIDL-Lite/" xmlns:dc="http://purl.org/dc/elements/1.1/" xmlns:upnp="urn:schemas-upnp-org:metadata-1-0/upnp/"&gt;&lt;item id="0" parentID="-1" restricted="false"&gt;&lt;dc:title&gt;Caf&#233; &amp; co&lt;/dc:title&gt;&lt;upnp:class&gt;object.item.videoItem&lt;/upnp:class&gt;&lt;res protocolInfo="http-get:*:video/mp4:*"&gt;http://ha.local:8123/media/a.mp4&lt;/res&gt;&lt;/item&gt;&lt;/DIDL-Lite&gt;</CurrentURIMetaData></u:SetAVTransportURI></s:Body></s:Envelope>"#;
        let call = parse_soap(body).unwrap();
        assert_eq!(call.action, "SetAVTransportURI");
        assert_eq!(call.arg("InstanceID"), Some("0"));
        assert_eq!(call.arg("CurrentURI"), Some("http://ha.local:8123/media/a.mp4?authSig=x&y=1"));
        let didl = parse_didl(call.arg("CurrentURIMetaData").unwrap());
        assert_eq!(didl.title.as_deref(), Some("Café & co"));
        assert_eq!(didl.class.as_deref(), Some("object.item.videoItem"));
        assert_eq!(didl.art, None);
    }

    #[test]
    fn cdata_comments_and_bad_documents() {
        let root = parse("<a x='1 > 0'><!-- no --><b><![CDATA[<raw> & co]]></b><c/></a>").unwrap();
        assert_eq!(root.attribute("x"), Some("1 > 0"));
        assert_eq!(root.child("b").unwrap().text, "<raw> & co");
        assert!(root.child("c").is_some());
        assert!(parse("<a><b></a>").is_err());
        assert_eq!(parse("<a>&nope; R&B &amp;</a>").unwrap().text, "&nope; R&B &");
        assert!(parse("<a>").is_err());
        assert_eq!(parse_didl("not xml"), Didl::default());
        let art = parse_didl(
            r#"<DIDL-Lite><item><dc:title>T</dc:title><upnp:albumArtURI dlna:profileID="JPEG_TN">http://x/c.jpg</upnp:albumArtURI></item></DIDL-Lite>"#,
        );
        assert_eq!(art.art.as_deref(), Some("http://x/c.jpg"));
        assert_eq!(escape(r#"<a href="x">&'"#), "&lt;a href=&quot;x&quot;&gt;&amp;&apos;");
    }

    #[test]
    fn deep_nesting_refused() {
        let nested = |depth: usize| "<a>".repeat(depth) + &"</a>".repeat(depth);
        assert!(parse(&nested(MAX_DEPTH)).is_ok());
        assert!(parse(&nested(MAX_DEPTH + 1)).is_err());
        // What overflowed the stack (an abort of the whole add-on): refused at once
        let body = format!("<s:Envelope><s:Body>{}</s:Body></s:Envelope>", nested(200_000));
        assert!(parse_soap(&body).is_err());
        assert_eq!(parse_didl(&nested(200_000)), Didl::default());
    }

    #[test]
    fn upnp_times() {
        assert_eq!(hms(0.0), "0:00:00");
        assert_eq!(hms(3725.4), "1:02:05");
        assert_eq!(parse_hms("0:01:02"), Some(62.0));
        assert_eq!(parse_hms("1:00:00.500"), Some(3600.5));
        assert_eq!(parse_hms("0:00:01.1/4"), Some(1.25));
        assert_eq!(parse_hms("-0:00:03"), Some(-3.0));
        assert_eq!(parse_hms("12"), None);
        assert_eq!(parse_hms("0:0x:00"), None);
    }

    /// 100 000 documents made from a SOAP call and a DIDL by random changes, cuts and nestings: the parsers never
    /// panic nor overflow the stack (AD2: a deep nesting is refused).
    #[test]
    fn random_documents_never_crash_the_parsers() {
        let mut seed: u64 = 0x9e37_79b9_7f4a_7c15;
        let mut random = move || {
            seed ^= seed << 13;
            seed ^= seed >> 7;
            seed ^= seed << 17;
            seed
        };
        let samples = [
            r#"<?xml version="1.0"?><s:Envelope xmlns:s="http://schemas.xmlsoap.org/soap/envelope/"><s:Body><u:SetAVTransportURI xmlns:u="urn:schemas-upnp-org:service:AVTransport:1"><InstanceID>0</InstanceID><CurrentURI>http://ha/a.mp4?x=1&amp;y=2</CurrentURI><CurrentURIMetaData>&lt;DIDL-Lite&gt;&lt;item&gt;&lt;dc:title&gt;T&lt;/dc:title&gt;&lt;/item&gt;&lt;/DIDL-Lite&gt;</CurrentURIMetaData></u:SetAVTransportURI></s:Body></s:Envelope>"#,
            r#"<DIDL-Lite xmlns="urn:schemas-upnp-org:metadata-1-0/DIDL-Lite/"><item id="1"><dc:title>Film &#233;t&#xe9;</dc:title><upnp:albumArtURI>http://ha/art.png</upnp:albumArtURI><res duration="0:01:02.500">http://ha/f.mkv</res></item></DIDL-Lite>"#,
        ];
        let alphabet = b"<>/&;#x=\"' ?!-[]abc:0";
        for _ in 0..100_000 {
            let mut text: Vec<u8> = samples[random() as usize % 2].bytes().collect();
            for _ in 0..random() % 8 {
                let at = random() as usize % text.len();
                match random() % 3 {
                    0 => text[at] = alphabet[random() as usize % alphabet.len()],
                    1 => text.truncate(at.max(1)),
                    _ => {
                        let open = "<a>".repeat((random() % 300) as usize);
                        text.splice(at..at, open.into_bytes());
                    }
                }
            }
            let text = String::from_utf8_lossy(&text);
            let _ = parse(&text);
            let _ = parse_soap(&text);
            let _ = parse_didl(&text);
        }
    }
}
