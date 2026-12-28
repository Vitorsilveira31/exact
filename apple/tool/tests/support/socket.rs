//! A WebSocket server for one loopback connection (RFC 6455), which a test drives by the frame.
use base64::Engine;
use sha1::{Digest, Sha1};
use std::io::{Read, Result, Write};
use std::net::TcpStream;

pub const TEXT: u8 = 1;
pub const CLOSE: u8 = 8;
pub const PING: u8 = 9;
pub const PONG: u8 = 10;

pub struct Request {
    pub path: String,
    head: String,
}

impl Request {
    pub fn read(stream: &mut TcpStream) -> Result<Self> {
        let mut head = Vec::new();
        while !head.ends_with(b"\r\n\r\n") {
            let mut byte = [0];
            stream.read_exact(&mut byte)?;
            head.push(byte[0]);
        }
        let head = String::from_utf8(head).unwrap();
        let path = head.split(' ').nth(1).unwrap().to_owned();
        Ok(Self { path, head })
    }

    pub fn header(&self, name: &str) -> Option<&str> {
        let mut rows = self.head.lines().filter_map(|line| line.split_once(": "));
        rows.find_map(|(key, value)| key.eq_ignore_ascii_case(name).then_some(value))
    }

    /// Accept the connection, with `extra` header lines.
    pub fn accept(&self, stream: &mut TcpStream, extra: &str) -> Result<()> {
        let key = self.header("Sec-WebSocket-Key").expect("a WebSocket key");
        let proof = Sha1::digest(format!("{key}258EAFA5-E914-47DA-95CA-C5AB0DC85B11"));
        let proof = base64::engine::general_purpose::STANDARD.encode(proof);
        write!(
            stream,
            "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n\
             Sec-WebSocket-Accept: {proof}\r\n{extra}\r\n"
        )
    }
}

pub fn send(stream: &mut TcpStream, kind: u8, body: &[u8]) -> Result<()> {
    let mut frame = vec![0x80 | kind];
    match body.len() {
        n @ ..=125 => frame.push(n as u8),
        n @ ..=65_535 => {
            frame.push(126);
            frame.extend((n as u16).to_be_bytes());
        }
        n => {
            frame.push(127);
            frame.extend((n as u64).to_be_bytes());
        }
    }
    frame.extend(body);
    stream.write_all(&frame)
}

/// The kind and the bytes of the client's next frame, which is short.
pub fn receive(stream: &mut TcpStream) -> Result<(u8, Vec<u8>)> {
    let mut head = [0; 2];
    stream.read_exact(&mut head)?;
    let mut length = usize::from(head[1] & 127);
    if length == 126 {
        let mut long = [0; 2];
        stream.read_exact(&mut long)?;
        length = u16::from_be_bytes(long).into();
    }
    let mut mask = [0; 4];
    stream.read_exact(&mut mask)?;
    let mut body = vec![0; length];
    stream.read_exact(&mut body)?;
    for (at, byte) in body.iter_mut().enumerate() {
        *byte ^= mask[at % 4];
    }
    Ok((head[0] & 15, body))
}
