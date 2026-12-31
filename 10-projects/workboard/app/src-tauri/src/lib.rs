use std::time::{SystemTime, UNIX_EPOCH};
use tauri::webview::PageLoadEvent;

// Colours the title bar like the page. "auto" follows the system. Android does this in MainActivity.kt.
#[tauri::command]
fn set_theme(window: tauri::WebviewWindow, theme: &str) -> tauri::Result<()> {
    window.set_theme(match theme {
        "light" => Some(tauri::Theme::Light),
        "dark" => Some(tauri::Theme::Dark),
        _ => None,
    })
}

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    // Only used by measure.ps1: prints the time when the page has loaded.
    let timing = std::env::var_os("WORKBOARD_TIMING").is_some();
    tauri::Builder::default()
        .invoke_handler(tauri::generate_handler![set_theme])
        .on_page_load(move |_, payload| {
            if timing && payload.event() == PageLoadEvent::Finished {
                let now = SystemTime::now().duration_since(UNIX_EPOCH).unwrap();
                println!("loaded {}", now.as_millis());
            }
        })
        .run(tauri::generate_context!())
        .expect("could not start Workboard");
}
