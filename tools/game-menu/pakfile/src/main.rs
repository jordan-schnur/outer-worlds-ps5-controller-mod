//! Lists a legacy .pak's index, or writes an uncompressed one from files on disk.
//! The game pack uses it for the one file of the menu mod that is not an asset (the tag ini);
//! retoc writes the assets into the IoStore container beside it.
//!
//!   ow2ds_pakfile list <pak>
//!   ow2ds_pakfile write <out.pak> <path in pak>=<file on disk> ...
use std::fs::File;
use std::io::{BufReader, BufWriter};
use std::process::ExitCode;

const MOUNT_POINT: &str = "../../../";

fn run(args: &[String]) -> Result<(), String> {
    match args.first().map(String::as_str) {
        Some("list") if args.len() == 2 => {
            let mut r = BufReader::new(File::open(&args[1]).map_err(|e| format!("{}: {e}", args[1]))?);
            let pak = repak::PakBuilder::new().reader(&mut r).map_err(|e| format!("{}: {e}", args[1]))?;
            println!("version {:?} mount {}", pak.version(), pak.mount_point());
            let mut files = pak.files();
            files.sort();
            for f in files {
                println!("{f}");
            }
            Ok(())
        }
        Some("write") if args.len() >= 3 => {
            let mut entries: Vec<(String, Vec<u8>)> = Vec::new();
            for spec in &args[2..] {
                let (inner, disk) = spec.split_once('=').ok_or(format!("expected <path in pak>=<file>: {spec}"))?;
                let data = std::fs::read(disk).map_err(|e| format!("{disk}: {e}"))?;
                entries.push((inner.to_string(), data));
            }
            // Sorted, so the same inputs always give the same bytes.
            entries.sort_by(|a, b| a.0.cmp(&b.0));
            let out = File::create(&args[1]).map_err(|e| format!("{}: {e}", args[1]))?;
            let mut w = repak::PakBuilder::new().writer(BufWriter::new(out), repak::Version::V11, MOUNT_POINT.to_string(), None);
            for (inner, data) in &entries {
                w.write_file(inner, false, data).map_err(|e| format!("{inner}: {e}"))?;
            }
            w.write_index().map_err(|e| format!("index: {e}"))?;
            Ok(())
        }
        _ => Err("usage: ow2ds_pakfile list <pak> | write <out.pak> <path in pak>=<file> ...".into()),
    }
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    match run(&args) {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("ow2ds_pakfile: {e}");
            ExitCode::FAILURE
        }
    }
}
