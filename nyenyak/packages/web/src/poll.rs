use crate::api;
use dioxus::prelude::*;
use gloo_timers::future::TimeoutFuture;
use js_sys::Date;
use ui::State;

const POLL_MS: u32 = 5000;
const STALE_MS: f64 = 15000.0;

#[derive(Clone, Copy)]
pub struct Room {
    state: Signal<Option<State>>,
    stale: Signal<bool>,
}

impl Room {
    pub fn state(&self) -> Option<State> {
        self.state.cloned()
    }

    pub fn stale(&self) -> bool {
        (self.stale)()
    }

    async fn refresh(mut self) -> bool {
        let Ok(state) = api::get_state().await else { return false };
        self.state.set(Some(state));
        true
    }

    pub async fn send(self, key: &'static str, value: String) -> bool {
        let ok = api::post(key, value).await;
        self.refresh().await;
        ok
    }
}

pub fn use_room() -> Room {
    let mut room = Room { state: use_signal(|| None), stale: use_signal(|| false) };
    use_future(move || async move {
        let mut last_ok = Date::now();
        loop {
            if room.refresh().await {
                last_ok = Date::now();
            }
            room.stale.set(Date::now() - last_ok > STALE_MS);
            TimeoutFuture::new(POLL_MS).await;
        }
    });
    room
}
