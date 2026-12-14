use crate::text;
use dioxus::prelude::*;
use std::{future::Future, pin::Pin};

pub type Sent = Pin<Box<dyn Future<Output = bool>>>;
// provided by the app as context: ui can't depend on the web crate, which owns the HTTP side
pub type Poster = Callback<(&'static str, String), Sent>;

#[component]
pub fn SendButton(
    label: &'static str,
    setting: &'static str,
    #[props(into)] value: String,
    ondone: EventHandler,
) -> Element {
    let poster = use_context::<Poster>();
    let mut busy = use_signal(|| false);
    let mut failed = use_signal(|| false);
    let send = move |_| {
        let sent = poster.call((setting, value.clone()));
        spawn(async move {
            busy.set(true);
            let ok = sent.await;
            busy.set(false);
            failed.set(!ok);
            if ok {
                ondone.call(());
            }
        });
    };
    rsx! {
        button { class: "btn", disabled: busy(), onclick: send,
            if busy() {
                span { class: "spinner" }
            } else {
                "{label}"
            }
        }
        if failed() {
            p { class: "error", "{text::SEND_FAILED}" }
        }
    }
}
