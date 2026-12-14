use crate::button::SendButton;
use crate::icons::Chevron;
use crate::text;
use dioxus::prelude::*;

#[component]
pub fn Alarm(alarm: String, onback: EventHandler, onsaved: EventHandler) -> Element {
    let mut time = use_signal(|| alarm.clone());
    rsx! {
        main { class: "alarm-screen",
            button { class: "back", aria_label: text::BACK, onclick: move |_| onback.call(()),
                Chevron { back: true }
            }
            h1 { "{text::ALARM_TITLE}" }
            p { class: "muted", "{text::ALARM_HINT}" }
            input {
                class: "time-input",
                r#type: "time",
                value: "{time}",
                oninput: move |e| time.set(e.value()),
            }
            SendButton { label: text::SAVE, setting: "alarm", value: time(), ondone: onsaved }
        }
    }
}
