//! The HTTP server of the add-on's programs (the relay, and the cast's renderers, which include this file): axum's
//! router behind the limits that axum::serve does not set. It builds hyper without a timer, so that a client that
//! sends half of its headers holds its connection for ever, and it accepts every connection. Here:
//! - a request's headers must come within HEADER_TIMEOUT;
//! - MAX_CONNECTIONS at once: beyond, the next ones wait in the listen queue;
//! - each request carries ConnectInfo<SocketAddr>, as with into_make_service_with_connect_info;
//! - HTTP/1.1 with upgrades (the cards' WebSocket).

use std::net::SocketAddr;
use std::sync::Arc;
use std::time::Duration;

use axum::Router;
use axum::extract::ConnectInfo;
use hyper_util::rt::{TokioIo, TokioTimer};
use hyper_util::service::TowerToHyperService;
use tokio::net::TcpListener;
use tokio::sync::Semaphore;

pub const HEADER_TIMEOUT: Duration = Duration::from_secs(10);
pub const MAX_CONNECTIONS: usize = 64;

/// Serves `app` on `listener`, for ever (a failed accept is retried).
pub async fn serve(listener: TcpListener, app: Router) {
    serve_within(listener, app, HEADER_TIMEOUT).await
}

async fn serve_within(listener: TcpListener, app: Router, header_timeout: Duration) {
    let permits = Arc::new(Semaphore::new(MAX_CONNECTIONS));
    loop {
        let permit = permits.clone().acquire_owned().await.expect("the semaphore is never closed");
        let (stream, remote) = match listener.accept().await {
            Ok(accepted) => accepted,
            Err(_) => {
                // Out of descriptors, or a connection reset before it was accepted: try again shortly.
                tokio::time::sleep(Duration::from_millis(100)).await;
                continue;
            }
        };
        let service = TowerToHyperService::new(app.clone().layer(axum::Extension(ConnectInfo::<SocketAddr>(remote))));
        tokio::spawn(async move {
            let _permit = permit;
            let mut builder = hyper::server::conn::http1::Builder::new();
            builder.timer(TokioTimer::new()).header_read_timeout(header_timeout);
            let _ = builder.serve_connection(TokioIo::new(stream), service).with_upgrades().await;
        });
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use axum::routing::get;
    use tokio::io::{AsyncReadExt, AsyncWriteExt};
    use tokio::net::TcpStream;

    const SHORT: Duration = Duration::from_millis(300);

    async fn server() -> SocketAddr {
        let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
        let address = listener.local_addr().unwrap();
        let app = Router::new().route(
            "/who",
            get(|ConnectInfo(remote): ConnectInfo<SocketAddr>| async move { remote.ip().to_string() }),
        );
        tokio::spawn(serve_within(listener, app, SHORT));
        address
    }

    async fn read_all(stream: &mut TcpStream) -> String {
        let mut answer = Vec::new();
        let _ = tokio::time::timeout(Duration::from_secs(2), stream.read_to_end(&mut answer)).await;
        String::from_utf8_lossy(&answer).to_string()
    }

    #[tokio::test]
    async fn answers_with_the_client_address() {
        let address = server().await;
        let mut stream = TcpStream::connect(address).await.unwrap();
        stream.write_all(b"GET /who HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n").await.unwrap();
        let answer = read_all(&mut stream).await;
        assert!(answer.starts_with("HTTP/1.1 200") && answer.ends_with("127.0.0.1"), "{answer}");
    }

    #[tokio::test]
    async fn half_sent_headers_are_dropped() {
        let address = server().await;
        let mut stream = TcpStream::connect(address).await.unwrap();
        stream.write_all(b"GET /who HTTP/1.1\r\nHost: x\r\n").await.unwrap();
        // Closed by the server after SHORT (0 bytes, or a 408 answer then the end), not held
        let answer = tokio::time::timeout(SHORT * 5, read_all(&mut stream)).await;
        assert!(answer.is_ok_and(|text| !text.contains("200")), "the connection is still held");
    }

    #[tokio::test]
    async fn connections_beyond_the_limit_wait() {
        let address = server().await;
        let mut held = Vec::new();
        for _ in 0..MAX_CONNECTIONS {
            held.push(TcpStream::connect(address).await.unwrap()); // connected, sends nothing yet
        }
        tokio::time::sleep(Duration::from_millis(100)).await;
        let mut late = TcpStream::connect(address).await.unwrap(); // in the listen queue
        late.write_all(b"GET /who HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n").await.unwrap();
        let mut buffer = [0u8; 64];
        let early = tokio::time::timeout(Duration::from_millis(100), late.read(&mut buffer)).await;
        assert!(early.is_err(), "served while {MAX_CONNECTIONS} connections are held");
        // The held ones are dropped after SHORT (no headers): the late one is served then
        let answer = read_all(&mut late).await;
        assert!(answer.starts_with("HTTP/1.1 200"), "{answer}");
    }
}
