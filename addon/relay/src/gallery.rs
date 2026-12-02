//! The add-on's gallery (PLAN-WEB, study E1): the images of a display kept in the add-on, for every browser of its
//! web page, when the display's `gallery` option is on. Stored as PNG in `<dir>/<display>/` (`/data/gallery` in the
//! add-on, kept by Home Assistant's backups; ZS_GALLERY_DIR for another), with an index.json of their names.
//!
//! HTTP, on the cards' port, for the display's web page (another origin: CORS headers, and the preflight):
//!   GET    /gallery/<display>              {"width","height","images":[{"id","name","saved"}]} (newest first)
//!   POST   /gallery/<display>?name=<name>  a PNG (512 KB at most) -> 201 {"id"}
//!   GET    /gallery/<display>/<id>         the PNG
//!   DELETE /gallery/<display>/<id>
//! 404 for a display without the option.

use std::path::PathBuf;
use std::sync::Arc;
use std::time::{SystemTime, UNIX_EPOCH};

use axum::body::Bytes;
use axum::extract::{Path as UrlPath, RawQuery, State};
use axum::http::{HeaderMap, HeaderValue, Method, StatusCode, header};
use axum::response::{IntoResponse, Response};
use serde_json::{Value, json};
use tokio::sync::Mutex;

use crate::logging::log;
use crate::{Lane, Shared};

pub const MAX_PNG: usize = 512 * 1024;
const MAX_IMAGES: usize = 500;
const PNG_SIGNATURE: &[u8] = b"\x89PNG\r\n\x1a\n";

/// One lock for every gallery: their index files are read, changed and written whole.
static LOCK: Mutex<()> = Mutex::const_new(());

pub fn root() -> PathBuf {
    std::env::var("ZS_GALLERY_DIR").map(PathBuf::from).unwrap_or_else(|_| PathBuf::from("/data/gallery"))
}

fn cors(mut response: Response) -> Response {
    let headers = response.headers_mut();
    headers.insert(header::ACCESS_CONTROL_ALLOW_ORIGIN, HeaderValue::from_static("*"));
    headers.insert(header::ACCESS_CONTROL_ALLOW_METHODS, HeaderValue::from_static("GET, POST, DELETE, OPTIONS"));
    headers.insert(header::ACCESS_CONTROL_ALLOW_HEADERS, HeaderValue::from_static("Content-Type"));
    // Chrome's private network access: a page of the local network asking another local address
    headers.insert("access-control-allow-private-network", HeaderValue::from_static("true"));
    response
}

fn error(status: StatusCode, text: &str) -> Response {
    cors((status, format!("{text}\n")).into_response())
}

fn lane<'a>(shared: &'a Shared, name: &str) -> Option<&'a Lane> {
    shared.lane(Some(name)).filter(|lane| lane.display.gallery)
}

fn folder(lane: &Lane) -> PathBuf {
    root().join(lane.display.slug())
}

async fn index(folder: &std::path::Path) -> Vec<Value> {
    let text = tokio::fs::read_to_string(folder.join("index.json")).await.unwrap_or_default();
    serde_json::from_str(&text).unwrap_or_default()
}

async fn write_index(folder: &std::path::Path, images: &[Value]) -> std::io::Result<()> {
    let temporary = folder.join("index.json.new");
    tokio::fs::write(&temporary, serde_json::to_vec(images)?).await?;
    tokio::fs::rename(&temporary, folder.join("index.json")).await
}

fn valid_id(id: &str) -> bool {
    !id.is_empty() && id.len() <= 32 && id.bytes().all(|b| b.is_ascii_lowercase() || b.is_ascii_digit())
}

/// GET, POST and OPTIONS of /gallery/<display>
pub async fn images(
    method: Method,
    UrlPath(display): UrlPath<String>,
    RawQuery(query): RawQuery,
    State(shared): State<Arc<Shared>>,
    headers: HeaderMap,
    body: Bytes,
) -> Response {
    if method == Method::OPTIONS {
        return cors(StatusCode::NO_CONTENT.into_response());
    }
    let Some(lane) = lane(&shared, &display) else { return error(StatusCode::NOT_FOUND, "no gallery for this display") };
    let folder = folder(lane);
    let _lock = LOCK.lock().await;
    let mut list = index(&folder).await;
    match method {
        Method::GET => cors(axum::Json(json!({
            "width": lane.display.width, "height": lane.display.height, "images": list,
        })).into_response()),
        Method::POST => {
            let png = headers.get(header::CONTENT_TYPE).is_some_and(|t| t.as_bytes().starts_with(b"image/png"));
            if !png || !body.starts_with(PNG_SIGNATURE) {
                return error(StatusCode::UNSUPPORTED_MEDIA_TYPE, "a PNG (Content-Type: image/png) is expected");
            }
            if body.len() > MAX_PNG {
                return error(StatusCode::PAYLOAD_TOO_LARGE, "512 KB at most");
            }
            if list.len() >= MAX_IMAGES {
                return error(StatusCode::INSUFFICIENT_STORAGE, "500 images at most: delete some");
            }
            let name = query.as_deref().and_then(|q| parameter(q, "name")).unwrap_or_default();
            let name: String = name.trim().chars().take(80).collect();
            let saved = SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_millis() as u64).unwrap_or(0);
            let mut id = format!("{saved:x}");
            while list.iter().any(|image| image["id"] == id.as_str()) {
                id.push('0');
            }
            let written = async {
                tokio::fs::create_dir_all(&folder).await?;
                tokio::fs::write(folder.join(format!("{id}.png")), &body).await?;
                list.insert(0, json!({"id": id, "name": if name.is_empty() { "image".to_string() } else { name }, "saved": saved}));
                write_index(&folder, &list).await
            };
            match written.await {
                Ok(()) => {
                    log(&format!("{}: gallery: image {id} saved ({} bytes)", lane.display.name, body.len()));
                    cors((StatusCode::CREATED, axum::Json(json!({"id": id}))).into_response())
                }
                Err(e) => error(StatusCode::INTERNAL_SERVER_ERROR, &format!("not saved: {e}")),
            }
        }
        _ => error(StatusCode::METHOD_NOT_ALLOWED, "GET, POST"),
    }
}

/// GET, DELETE and OPTIONS of /gallery/<display>/<id>
pub async fn image(
    method: Method,
    UrlPath((display, id)): UrlPath<(String, String)>,
    State(shared): State<Arc<Shared>>,
) -> Response {
    if method == Method::OPTIONS {
        return cors(StatusCode::NO_CONTENT.into_response());
    }
    let Some(lane) = lane(&shared, &display) else { return error(StatusCode::NOT_FOUND, "no gallery for this display") };
    let id = id.trim_end_matches(".png");
    if !valid_id(id) {
        return error(StatusCode::NOT_FOUND, "no such image");
    }
    let folder = folder(lane);
    match method {
        Method::GET => match tokio::fs::read(folder.join(format!("{id}.png"))).await {
            Ok(png) => cors(([(header::CONTENT_TYPE, "image/png"), (header::CACHE_CONTROL, "max-age=31536000, immutable")], png)
                .into_response()),
            Err(_) => error(StatusCode::NOT_FOUND, "no such image"),
        },
        Method::DELETE => {
            let _lock = LOCK.lock().await;
            let mut list = index(&folder).await;
            let before = list.len();
            list.retain(|image| image["id"] != id);
            if list.len() == before {
                return error(StatusCode::NOT_FOUND, "no such image");
            }
            let _ = tokio::fs::remove_file(folder.join(format!("{id}.png"))).await;
            match write_index(&folder, &list).await {
                Ok(()) => {
                    log(&format!("{}: gallery: image {id} deleted", lane.display.name));
                    cors(StatusCode::NO_CONTENT.into_response())
                }
                Err(e) => error(StatusCode::INTERNAL_SERVER_ERROR, &format!("not deleted: {e}")),
            }
        }
        _ => error(StatusCode::METHOD_NOT_ALLOWED, "GET, DELETE"),
    }
}

/// A parameter of a query string, percent-decoded ('+' is a space).
fn parameter(query: &str, wanted: &str) -> Option<String> {
    query.split('&').find_map(|pair| {
        let (key, value) = pair.split_once('=').unwrap_or((pair, ""));
        (key == wanted).then(|| decode(value))
    })
}

fn decode(text: &str) -> String {
    let bytes = text.as_bytes();
    let mut out = Vec::with_capacity(bytes.len());
    let mut i = 0;
    while i < bytes.len() {
        match bytes[i] {
            b'+' => out.push(b' '),
            b'%' if i + 2 < bytes.len() => {
                let hex = std::str::from_utf8(&bytes[i + 1..i + 3]).ok().and_then(|h| u8::from_str_radix(h, 16).ok());
                match hex {
                    Some(byte) => {
                        out.push(byte);
                        i += 2;
                    }
                    None => out.push(b'%'),
                }
            }
            byte => out.push(byte),
        }
        i += 1;
    }
    String::from_utf8_lossy(&out).into_owned()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn query_names() {
        assert_eq!(parameter("name=Caf%C3%A9+du+soir&x=1", "name").as_deref(), Some("Café du soir"));
        assert_eq!(parameter("x=1", "name"), None);
        assert_eq!(decode("100%"), "100%");
        assert_eq!(decode("%zz"), "%zz");
    }

    #[test]
    fn ids() {
        assert!(valid_id("19d2a0c4f10"));
        assert!(!valid_id("../index"));
        assert!(!valid_id(""));
    }
}
