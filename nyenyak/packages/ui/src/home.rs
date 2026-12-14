use crate::icons::{Bed, Breeze, Chevron, Curtain, SkyIcon, Sun};
use crate::text::{self, Sky};
use crate::State;
use dioxus::prelude::*;

#[component]
pub fn Home(state: State, hour: u32, toast: bool, onalarm: EventHandler) -> Element {
    rsx! {
        main { class: "home",
            if state.wake == "ramping" {
                div { class: "sunrise-banner", "{text::RAMPING}" }
            }
            header { class: "greeting",
                h1 { "{text::greeting(hour)}" }
                p { "{text::summary(&state, hour)}" }
            }
            Hero { t: state.t, hu: state.hu, sky: if text::period(hour) == "malam" { Sky::Moon } else { Sky::Sun } }
            StatusCards { state: state.clone(), hour }
            AlarmCard { state, onclick: onalarm }
            if toast {
                div { class: "toast", "{text::SAVED}" }
            }
        }
    }
}

#[component]
fn Hero(t: Option<f32>, hu: Option<f32>, sky: Sky) -> Element {
    rsx! {
        section { class: "hero sky",
            div { class: "hero-icon float", SkyIcon { sky } }
            p { class: "hero-label", "{text::ROOM}" }
            p { class: "hero-temp", {t.map(text::degrees).unwrap_or("–".into())} }
            div { class: "hero-row",
                if let Some(t) = t {
                    span { class: "chip", "{text::mood(t)}" }
                }
                if let Some(hu) = hu {
                    span { "{text::humidity(hu)}" }
                }
            }
        }
    }
}

#[component]
fn StatusCards(state: State, hour: u32) -> Element {
    rsx! {
        div { class: "cards",
            StatusCard { class: "outside", title: text::OUTSIDE, line: text::outside(&state),
                SkyIcon { sky: text::sky(&state.weather, hour) }
            }
            StatusCard { class: "sleep", title: text::SLEEP, line: text::sleep_line(&state.sleep),
                Bed {}
            }
            StatusCard { class: "air", title: text::AIR, line: text::air_line(&state),
                Breeze {}
            }
            if let Some(window) = &state.window {
                StatusCard { class: "curtain", title: text::CURTAIN, line: text::curtain(window.pos),
                    Curtain {}
                }
            }
        }
    }
}

#[component]
fn StatusCard(class: &'static str, title: &'static str, #[props(into)] line: String, children: Element) -> Element {
    rsx! {
        article { class: "card {class}",
            div { class: "card-icon", {children} }
            h2 { "{title}" }
            p { "{line}" }
        }
    }
}

#[component]
fn AlarmCard(state: State, onclick: EventHandler) -> Element {
    rsx! {
        button { class: "alarm-card", onclick: move |_| onclick.call(()),
            div { class: "alarm-icon", Sun {} }
            div { class: "alarm-text",
                p { class: "alarm-time", "{text::alarm_title(&state.alarm)}" }
                p { class: "muted", "{text::alarm_line(&state)}" }
            }
            Chevron { back: false }
        }
    }
}
