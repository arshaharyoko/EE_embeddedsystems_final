use crate::State;

pub const NAME: &str = "Arsha";
pub const APP_NAME: &str = "Nyenyak";
pub const TAGLINE: &str = "Tidur nyenyak, sisanya biar kami yang urus.";
pub const CONNECTING: &str = "Sedang menyambung ke kamar…";
pub const RAMPING: &str = "Pagi hampir tiba ☀️ Kamar sedang dihangatkan.";
pub const ROOM: &str = "Kamar sekarang";
pub const OUTSIDE: &str = "Di luar";
pub const SLEEP: &str = "Tidurmu";
pub const AIR: &str = "Udara";
pub const CURTAIN: &str = "Tirai";
pub const BACK: &str = "Kembali";
pub const ALARM_TITLE: &str = "Jam bangun";
pub const ALARM_HINT: &str = "Ketuk jam untuk mengubahnya.";
pub const SAVE: &str = "Simpan";
pub const SAVED: &str = "Alarm diatur ✓";
pub const AWAKE: &str = "Aku sudah bangun";
pub const SEND_FAILED: &str = "Belum tersambung ke kamar. Coba lagi, ya.";

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Sky {
    Sun,
    Moon,
    Cloud,
    Rain,
    Storm,
}

pub fn period(hour: u32) -> &'static str {
    match hour {
        5..=9 => "pagi",
        10..=16 => "siang",
        17..=18 => "sore",
        _ => "malam",
    }
}

pub fn greeting(hour: u32) -> String {
    format!("Selamat {}, {NAME} 👋", period(hour))
}

fn half(v: f32) -> f32 {
    (v * 2.0).round() / 2.0
}

// judged on the rounded value, so the word always matches the number on screen
pub fn mood(t: f32) -> &'static str {
    match half(t) {
        t if t < 22.0 => "Dingin",
        t if t < 26.0 => "Sejuk",
        t if t <= 28.0 => "Hangat",
        _ => "Gerah",
    }
}

pub fn degrees(v: f32) -> String {
    format!("{}°", half(v)).replace('.', ",")
}

pub fn humidity(hu: f32) -> String {
    format!("Kelembapan {hu:.0}%")
}

pub fn summary(s: &State, hour: u32) -> String {
    let room = match s.t {
        Some(t) => format!("Kamarmu {}", mood(t).to_lowercase()),
        None => "Kamarmu sedang diperiksa".to_string(),
    };
    let curtain = match &s.window {
        Some(w) => format!(" dan {}", curtain(w.pos).to_lowercase()),
        None => String::new(),
    };
    let closing = match period(hour) {
        "malam" => "Selamat beristirahat.",
        "pagi" => "Semoga harimu menyenangkan.",
        _ => "Semua sudah diurus.",
    };
    format!("{room}{curtain}. {closing}")
}

pub fn outside(s: &State) -> String {
    match s.out_t {
        Some(t) if !s.weather.is_empty() => {
            format!("Di luar {}, {}.", degrees(t), s.weather.to_lowercase())
        }
        Some(t) => format!("Di luar {}.", degrees(t)),
        None => "Cuaca belum tersedia.".to_string(),
    }
}

pub fn sky(weather: &str, hour: u32) -> Sky {
    match weather {
        w if w.contains("Petir") => Sky::Storm,
        w if w.contains("Hujan") => Sky::Rain,
        "" | "Cerah" if period(hour) == "malam" => Sky::Moon,
        "" | "Cerah" => Sky::Sun,
        _ => Sky::Cloud,
    }
}

pub fn sleep_line(sleep: &str) -> &'static str {
    match sleep {
        "still" => "Tidur pulas 😴",
        "light" => "Tidur ringan",
        "restless" => "Sedikit gelisah, kamar sedang disesuaikan",
        "absent" => "Belum di kasur",
        _ => "Kamera sedang istirahat",
    }
}

pub fn air_line(s: &State) -> String {
    match (s.wake.as_str(), s.ac_on) {
        ("ramping" | "awake", _) => "Kamar dihangatkan pelan-pelan untuk pagi".to_string(),
        (_, true) => format!("AC menjaga kamar di {}", degrees(s.target)),
        _ => "AC istirahat".to_string(),
    }
}

pub fn curtain(pos: f32) -> String {
    match pos {
        p if p < 5.0 => "Tirai tertutup".to_string(),
        p if p > 95.0 => "Tirai terbuka".to_string(),
        p => format!("Tirai terbuka {p:.0}%"),
    }
}

pub fn alarm_title(alarm: &str) -> String {
    format!("Bangun jam {alarm}")
}

pub fn alarm_line(s: &State) -> String {
    if s.smart_wake == "OFF" {
        return "Smart wake mati".to_string();
    }
    match wake_start(&s.alarm, s.wake_win, &s.weather) {
        Some(start) => format!("Kamar mulai menyiapkan pagimu jam {start}"),
        None => String::new(),
    }
}

// same rule as the firmware's wakeWindowSec(): anything but "Cerah…" adds 15 minutes
pub fn wake_start(alarm: &str, window_min: i32, weather: &str) -> Option<String> {
    let (h, m) = alarm.split_once(':')?;
    let alarm_min = h.parse::<i32>().ok()? * 60 + m.parse::<i32>().ok()?;
    let overcast = !weather.is_empty() && !weather.starts_with("Cerah");
    let start = (alarm_min - window_min - if overcast { 15 } else { 0 }).rem_euclid(24 * 60);
    Some(format!("{:02}:{:02}", start / 60, start % 60))
}

pub fn wake_title() -> String {
    format!("Waktunya bangun, {NAME}! ☀️")
}

#[cfg(test)]
mod tests;
