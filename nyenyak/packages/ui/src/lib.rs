use dioxus::prelude::*;

mod alarm;
mod button;
mod home;
mod icons;
mod state;
pub mod text;
mod wake;

pub use alarm::Alarm;
pub use button::{Poster, Sent};
pub use home::Home;
pub use state::{State, Window};
pub use wake::{Splash, Wake};

pub const STYLE: Asset = asset!("/assets/style.css");
