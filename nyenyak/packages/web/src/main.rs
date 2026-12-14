use dioxus::prelude::*;
use ui::{text, Alarm, Home, Poster, Sent, Splash, Wake};

mod api;
mod poll;

#[derive(Clone, Copy, PartialEq)]
enum Screen {
    Home,
    Alarm,
}

fn main() {
    dioxus::launch(App);
}

#[component]
fn App() -> Element {
    let room = poll::use_room();
    let mut screen = use_signal(|| Screen::Home);
    let mut toast = use_signal(|| false);
    use_context_provider(|| Poster::new(move |(key, value)| -> Sent { Box::pin(room.send(key, value)) }));
    let hour = js_sys::Date::new_0().get_hours();
    let view = match room.state() {
        None => rsx! { Splash {} },
        Some(state) if state.wake == "awake" => rsx! { Wake { state } },
        Some(state) if screen() == Screen::Alarm => rsx! {
            Alarm {
                alarm: state.alarm,
                onback: move |_| screen.set(Screen::Home),
                onsaved: move |_| { toast.set(true); screen.set(Screen::Home); },
            }
        },
        Some(state) => rsx! {
            Home {
                state,
                hour,
                toast: toast(),
                onalarm: move |_| { toast.set(false); screen.set(Screen::Alarm); },
            }
        },
    };
    rsx! {
        document::Stylesheet { href: ui::STYLE }
        div { class: "app {text::period(hour)}",
            if room.stale() {
                div { class: "banner", "{text::CONNECTING}" }
            }
            {view}
        }
    }
}
