use std::time::{SystemTime, UNIX_EPOCH};
use tauri::webview::PageLoadEvent;

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    // Only used by measure.ps1: prints the time when the page has loaded.
    let timing = std::env::var_os("WORKBOARD_TIMING").is_some();
    tauri::Builder::default()
        .on_page_load(move |_, payload| {
            if timing && payload.event() == PageLoadEvent::Finished {
                let now = SystemTime::now().duration_since(UNIX_EPOCH).unwrap();
                println!("loaded {}", now.as_millis());
            }
        })
        .run(tauri::generate_context!())
        .expect("could not start Workboard");
}
