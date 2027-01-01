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

// Hands one appointment to the calendar app. The page only supplies the text: the place and the file type are fixed here.
// Android does this in MainActivity.kt.
#[tauri::command]
fn open_calendar(ics: String) -> Result<(), String> {
    if !ics.starts_with("BEGIN:VCALENDAR\r\n") || ics.len() > 1_000_000 {
        return Err("not an appointment".into());
    }
    let dir = std::env::temp_dir().join("workboard");
    std::fs::create_dir_all(&dir).map_err(|e| e.to_string())?;
    let file = dir.join("appointment.ics");
    std::fs::write(&file, ics).map_err(|e| e.to_string())?;
    let opener = if cfg!(windows) { "explorer.exe" } else { "xdg-open" };
    std::process::Command::new(opener).arg(&file).spawn().map(|_| ()).map_err(|e| e.to_string())
}

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    // Only used by measure.ps1: prints the time when the page has loaded.
    let timing = std::env::var_os("WORKBOARD_TIMING").is_some();
    tauri::Builder::default()
        .invoke_handler(tauri::generate_handler![set_theme, open_calendar])
        .on_page_load(move |_, payload| {
            if timing && payload.event() == PageLoadEvent::Finished {
                let now = SystemTime::now().duration_since(UNIX_EPOCH).unwrap();
                println!("loaded {}", now.as_millis());
            }
        })
        .run(tauri::generate_context!())
        .expect("could not start Workboard");
}
