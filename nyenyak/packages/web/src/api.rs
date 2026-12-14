use gloo_net::http::Request;
use ui::State;
use web_sys::AbortSignal;

const BASE: &str = match option_env!("NYENYAK_API") {
    Some(url) => url,
    None => "",
};
// an unplugged rack never answers; without this Safari waits over a minute per request
const TIMEOUT_MS: u32 = 4000;

pub async fn get_state() -> Result<State, gloo_net::Error> {
    let response = Request::get(&format!("{BASE}/api/state"))
        .abort_signal(Some(&AbortSignal::timeout_with_u32(TIMEOUT_MS)))
        .send()
        .await?;
    response.json().await
}

pub async fn post(key: &str, value: String) -> bool {
    let request = Request::post(&format!("{BASE}/api/set/{key}"))
        .abort_signal(Some(&AbortSignal::timeout_with_u32(TIMEOUT_MS)))
        .body(value);
    match request {
        Ok(request) => request.send().await.is_ok_and(|response| response.ok()),
        Err(_) => false,
    }
}
