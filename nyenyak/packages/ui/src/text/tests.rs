use super::*;
use crate::Window;

#[test]
fn periods_follow_the_clock() {
    assert_eq!(
        [4, 5, 9, 10, 16, 17, 18, 19].map(period),
        ["malam", "pagi", "pagi", "siang", "siang", "sore", "sore", "malam"]
    );
}

#[test]
fn moods_follow_the_temperature() {
    assert_eq!(
        [21.7, 21.8, 25.7, 25.8, 28.2, 28.3].map(mood),
        ["Dingin", "Sejuk", "Sejuk", "Hangat", "Hangat", "Gerah"]
    );
}

#[test]
fn degrees_round_to_halves_with_a_comma() {
    assert_eq!(degrees(25.0), "25°");
    assert_eq!(degrees(27.49), "27,5°");
}

#[test]
fn curtain_thresholds() {
    assert_eq!(curtain(2.0), "Tirai tertutup");
    assert_eq!(curtain(40.0), "Tirai terbuka 40%");
    assert_eq!(curtain(99.0), "Tirai terbuka");
}

#[test]
fn wake_start_adds_time_when_not_clear() {
    assert_eq!(wake_start("06:30", 30, "Cerah Berawan").as_deref(), Some("06:00"));
    assert_eq!(wake_start("06:30", 30, "Berawan").as_deref(), Some("05:45"));
    assert_eq!(wake_start("00:10", 30, "").as_deref(), Some("23:40"));
    assert_eq!(wake_start("", 30, ""), None);
}

#[test]
fn summary_reads_naturally() {
    let s = State { t: Some(24.0), window: Some(Window { pos: 0.0 }), ..Default::default() };
    assert_eq!(summary(&s, 22), "Kamarmu sejuk dan tirai tertutup. Selamat beristirahat.");
}

#[test]
fn sky_matches_bmkg_words() {
    assert_eq!(sky("Hujan Petir", 12), Sky::Storm);
    assert_eq!(sky("Hujan Ringan", 12), Sky::Rain);
    assert_eq!(sky("Berawan", 12), Sky::Cloud);
    assert_eq!(sky("Cerah", 23), Sky::Moon);
}
