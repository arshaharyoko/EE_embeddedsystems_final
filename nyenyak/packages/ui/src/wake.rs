use crate::button::SendButton;
use crate::icons::{Moon, Sun};
use crate::{text, State};
use dioxus::prelude::*;

#[component]
pub fn Splash() -> Element {
    rsx! {
        main { class: "splash",
            div { class: "logo float", Moon {} }
            h1 { class: "wordmark", "{text::APP_NAME}" }
            p { "{text::TAGLINE}" }
        }
    }
}

#[component]
pub fn Wake(state: State) -> Element {
    rsx! {
        main { class: "wake",
            div { class: "wake-sun float", Sun {} }
            h1 { "{text::wake_title()}" }
            p { "{text::outside(&state)}" }
            SendButton { label: text::AWAKE, setting: "wake", value: "DISMISS", ondone: |_| {} }
        }
    }
}
