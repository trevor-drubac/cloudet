use std::time::{SystemTime, UNIX_EPOCH};
use tauri::webview::{NewWindowResponse, PageLoadEvent};
use tauri::{Manager, Url};

// Colours the title bar like the page. "auto" follows the system. Android does this in MainActivity.kt.
#[tauri::command]
fn set_theme(window: tauri::WebviewWindow, theme: &str) -> tauri::Result<()> {
    window.set_theme(match theme {
        "light" => Some(tauri::Theme::Light),
        "dark" => Some(tauri::Theme::Dark),
        _ => None,
    })
}

// Opens a file or web address with the program that the system has for it.
#[cfg(windows)]
fn open_outside(target: &std::ffi::OsStr) -> Result<(), String> {
    use std::os::windows::ffi::OsStrExt;
    #[link(name = "shell32")]
    extern "system" {
        fn ShellExecuteW(window: isize, verb: *const u16, file: *const u16, args: *const u16, dir: *const u16, show: i32) -> isize;
    }
    let wide = |s: &std::ffi::OsStr| s.encode_wide().chain([0]).collect::<Vec<u16>>();
    let (verb, file) = (wide("open".as_ref()), wide(target));
    // SAFETY: both texts end with a zero and live until the call returns. The other pointers may be null.
    let result = unsafe { ShellExecuteW(0, verb.as_ptr(), file.as_ptr(), std::ptr::null(), std::ptr::null(), 1) };
    if result > 32 { Ok(()) } else { Err(format!("could not be opened ({result})")) }
}
#[cfg(not(windows))]
fn open_outside(target: &std::ffi::OsStr) -> Result<(), String> {
    std::process::Command::new("xdg-open").arg(target).spawn().map(|_| ()).map_err(|e| e.to_string())
}

// Only web pages. Without this check, a link could start a program or open a local file.
fn web_address(link: &str) -> Option<Url> {
    Url::parse(link).ok().filter(|u| matches!(u.scheme(), "http" | "https") && u.host_str().is_some())
}

// Links open in the browser, never inside Workboard. Android does this in MainActivity.kt.
#[tauri::command]
fn open_link(link: &str) -> Result<(), String> {
    open_outside(web_address(link).ok_or("not a web address")?.as_str().as_ref())
}

// The only page that may be shown in the window is Workboard itself.
fn is_workboard(url: &Url) -> bool {
    let (scheme, host) = if cfg!(any(windows, target_os = "android")) { ("http", "tauri.localhost") } else { ("tauri", "localhost") };
    url.scheme() == scheme && url.host_str() == Some(host) && url.port().is_none()
}

// The appointment that is being handed over. It is in the app's own folder, which other users of the computer cannot read.
fn calendar_file(app: &tauri::AppHandle) -> tauri::Result<std::path::PathBuf> {
    Ok(app.path().app_cache_dir()?.join("appointment.ics"))
}

// Hands one appointment to the calendar app. The page only supplies the text: the place and the file type are fixed here.
// Android does this in MainActivity.kt.
#[tauri::command]
fn open_calendar(app: tauri::AppHandle, ics: String) -> Result<(), String> {
    if !ics.starts_with("BEGIN:VCALENDAR\r\n") || ics.len() > 1_000_000 {
        return Err("not an appointment".into());
    }
    let file = calendar_file(&app).map_err(|e| e.to_string())?;
    let mut dir = std::fs::DirBuilder::new();
    dir.recursive(true);
    #[cfg(unix)]
    std::os::unix::fs::DirBuilderExt::mode(&mut dir, 0o700);
    dir.create(file.parent().unwrap()).map_err(|e| e.to_string())?;
    let mut options = std::fs::OpenOptions::new();
    options.write(true).create(true).truncate(true);
    #[cfg(unix)]
    std::os::unix::fs::OpenOptionsExt::mode(&mut options, 0o600);
    options.open(&file).and_then(|mut f| std::io::Write::write_all(&mut f, ics.as_bytes())).map_err(|e| e.to_string())?;
    open_outside(file.as_os_str())
}

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    // Only used by measure.ps1: prints the time when the page has loaded.
    let timing = std::env::var_os("WORKBOARD_TIMING").is_some();
    tauri::Builder::default()
        .invoke_handler(tauri::generate_handler![set_theme, open_calendar, open_link])
        .setup(|app| {
            // The calendar app has read it by now.
            let _ = calendar_file(app.handle()).map(std::fs::remove_file);
            tauri::WebviewWindowBuilder::from_config(app.handle(), &app.config().app.windows[0])?
                .on_navigation(is_workboard)
                .on_new_window(|_, _| NewWindowResponse::Deny)
                // Otherwise the web view keeps its own copy of what you type in fields.
                .general_autofill_enabled(false)
                .build()?;
            Ok(())
        })
        .on_page_load(move |_, payload| {
            if timing && payload.event() == PageLoadEvent::Finished {
                let now = SystemTime::now().duration_since(UNIX_EPOCH).unwrap();
                println!("loaded {}", now.as_millis());
            }
        })
        .run(tauri::generate_context!())
        .expect("could not start Workboard");
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn only_web_addresses_open() {
        for ok in ["https://example.com/a?b=c&d=e", "http://example.com"] {
            assert!(web_address(ok).is_some(), "{ok}");
        }
        for bad in ["file:///C:/Windows/System32/calc.exe", "C:\\Windows\\System32\\calc.exe", "calc.exe", "\\\\server\\share\\a.exe", "javascript:alert(1)", "ms-settings:", "search-ms:query=a", "data:text/html,a", "--help", ""] {
            assert!(web_address(bad).is_none(), "{bad}");
        }
    }

    #[test]
    fn only_workboard_shows_in_the_window() {
        let own = if cfg!(windows) { "http://tauri.localhost/" } else { "tauri://localhost/" };
        assert!(is_workboard(&own.parse().unwrap()));
        for bad in ["https://example.com/", "http://tauri.localhost.example.com/", "http://tauri.localhost:8080/", "http://tauri.localhost@example.com/", "file:///C:/a.html", "data:text/html,a", "about:blank"] {
            assert!(!is_workboard(&bad.parse().unwrap()), "{bad}");
        }
    }
}
