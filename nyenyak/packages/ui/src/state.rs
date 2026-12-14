use serde::Deserialize;

#[derive(Clone, Debug, Default, PartialEq, Deserialize)]
#[serde(default)]
pub struct State {
    pub t: Option<f32>,
    pub hu: Option<f32>,
    pub target: f32,
    pub ac_on: bool,
    pub sleep: String,
    pub out_t: Option<f32>,
    pub weather: String,
    pub smart_wake: String,
    pub wake: String,
    pub wake_win: i32,
    pub alarm: String,
    pub window: Option<Window>,
}

#[derive(Clone, Debug, Default, PartialEq, Deserialize)]
#[serde(default)]
pub struct Window {
    pub pos: f32,
}
