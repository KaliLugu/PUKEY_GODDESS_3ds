// decode oodle                   stdin: [compressed size u32][final size u32][data]...
// decode bc7 <width> <height>    stdin: BC7 blocks; stdout: RGBA pixels
use std::io::{stdin, stdout, Read, Write};

pub fn oodle(input: &[u8]) -> Vec<u8> {
    let mut out = Vec::new();
    let mut extractor = oozextract::Extractor::new();
    let u32_at = |p: usize| u32::from_le_bytes(input[p..p + 4].try_into().unwrap()) as usize;
    let mut p = 0;
    while p < input.len() {
        let (packed, size) = (u32_at(p), u32_at(p + 4));
        p += 8;
        let mut block = vec![0u8; size];
        if let Err(e) = extractor.read_from_slice(&input[p..p + packed], &mut block) {
            eprintln!("unreadable Oodle block: {:?}", e);
            std::process::exit(1);
        }
        out.extend_from_slice(&block);
        p += packed;
    }
    out
}

pub fn bc7(input: &[u8], width: usize, height: usize) -> Vec<u8> {
    let mut out = vec![0u8; width * height * 4];
    for (i, block) in input.chunks_exact(16).enumerate() {
        let (bx, by) = (i % width.div_ceil(4) * 4, i / width.div_ceil(4) * 4);
        let mut px = [0u8; 64];
        bcdec_rs::bc7(block, &mut px, 16);
        for y in 0..4.min(height.saturating_sub(by)) {
            let n = 4.min(width - bx) * 4;
            let at = ((by + y) * width + bx) * 4;
            out[at..at + n].copy_from_slice(&px[y * 16..y * 16 + n]);
        }
    }
    out
}

fn main() {
    let args: Vec<String> = std::env::args().collect();
    let mut input = Vec::new();
    stdin().read_to_end(&mut input).unwrap();
    let out = match args.get(1).map(String::as_str) {
        Some("oodle") => oodle(&input),
        Some("bc7") => bc7(&input, args[2].parse().unwrap(), args[3].parse().unwrap()),
        _ => {
            eprintln!("usage : decode oodle | decode bc7 <largeur> <hauteur>");
            std::process::exit(2);
        }
    };
    stdout().write_all(&out).unwrap();
}
