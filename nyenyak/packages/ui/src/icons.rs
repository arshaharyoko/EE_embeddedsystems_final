use crate::text::Sky;
use dioxus::prelude::*;

#[component]
pub fn SkyIcon(sky: Sky) -> Element {
    match sky {
        Sky::Sun => rsx! { Sun {} },
        Sky::Moon => rsx! { Moon {} },
        Sky::Cloud => rsx! { Cloud {} },
        Sky::Rain => rsx! { Rain {} },
        Sky::Storm => rsx! { Storm {} },
    }
}

#[component]
pub fn Sun() -> Element {
    rsx! {
        svg { class: "icon", view_box: "0 0 64 64",
            g { stroke: "#FFB547", stroke_width: "4", stroke_linecap: "round",
                for angle in (0..360).step_by(45) {
                    line { x1: "32", y1: "5", x2: "32", y2: "12", transform: "rotate({angle} 32 32)" }
                }
            }
            circle { cx: "32", cy: "32", r: "14", fill: "#FFD25A" }
        }
    }
}

#[component]
pub fn Moon() -> Element {
    rsx! {
        svg { class: "icon", view_box: "0 0 64 64",
            path { d: "M40 10A22 22 0 1 0 54 46A20 20 0 0 1 40 10Z", fill: "#FFE7A3" }
            circle { cx: "13", cy: "14", r: "2", fill: "#FFFFFF" }
            circle { cx: "9", cy: "30", r: "1.5", fill: "#FFFFFF" }
        }
    }
}

#[component]
fn CloudShape(fill: &'static str) -> Element {
    rsx! {
        g { fill,
            circle { cx: "24", cy: "34", r: "11" }
            circle { cx: "37", cy: "27", r: "14" }
            circle { cx: "48", cy: "36", r: "9" }
            rect { x: "13", y: "34", width: "44", height: "11", rx: "5.5" }
        }
    }
}

#[component]
pub fn Cloud() -> Element {
    rsx! {
        svg { class: "icon", view_box: "0 0 64 64",
            circle { cx: "46", cy: "20", r: "10", fill: "#FFD25A" }
            CloudShape { fill: "#FFFFFF" }
        }
    }
}

#[component]
pub fn Rain() -> Element {
    rsx! {
        svg { class: "icon", view_box: "0 0 64 64",
            CloudShape { fill: "#E8EEFF" }
            g { stroke: "#9CC6FF", stroke_width: "4", stroke_linecap: "round",
                line { x1: "22", y1: "51", x2: "19", y2: "58" }
                line { x1: "34", y1: "51", x2: "31", y2: "58" }
                line { x1: "46", y1: "51", x2: "43", y2: "58" }
            }
        }
    }
}

#[component]
pub fn Storm() -> Element {
    rsx! {
        svg { class: "icon", view_box: "0 0 64 64",
            CloudShape { fill: "#D3DBEF" }
            polygon { points: "34,40 25,54 32,54 28,63 42,47 35,47 39,40", fill: "#FFD25A" }
        }
    }
}

#[component]
pub fn Bed() -> Element {
    rsx! {
        svg { class: "icon", view_box: "0 0 64 64",
            rect { x: "7", y: "18", width: "6", height: "36", rx: "3", fill: "#E3E0FF" }
            rect { x: "51", y: "38", width: "6", height: "16", rx: "3", fill: "#E3E0FF" }
            rect { x: "7", y: "36", width: "50", height: "12", rx: "4", fill: "#B8AEFF" }
            rect { x: "14", y: "27", width: "14", height: "9", rx: "4.5", fill: "#FFFFFF" }
            path { d: "M30 36c0-6 4-9 10-9h9a8 8 0 0 1 8 8v1z", fill: "#D9D3FF" }
        }
    }
}

#[component]
pub fn Breeze() -> Element {
    rsx! {
        svg { class: "icon", view_box: "0 0 64 64",
            g { fill: "none", stroke: "#E6FFFB", stroke_width: "4", stroke_linecap: "round",
                path { d: "M8 24h28a7 7 0 1 0-7-7" }
                path { d: "M8 34h38a8 8 0 1 1-8 8" }
                path { d: "M8 44h18" }
            }
        }
    }
}

#[component]
pub fn Curtain() -> Element {
    rsx! {
        svg { class: "icon", view_box: "0 0 64 64",
            path { d: "M6 10h52", stroke: "#FFFFFF", stroke_width: "4", stroke_linecap: "round" }
            path { d: "M9 13h17c-2 15-6 30-14 42H9z", fill: "#FFE6D9" }
            path { d: "M55 13H38c2 15 6 30 14 42h3z", fill: "#FFE6D9" }
        }
    }
}

#[component]
pub fn Chevron(back: bool) -> Element {
    let d = if back { "M15 5l-7 7 7 7" } else { "M9 5l7 7-7 7" };
    rsx! {
        svg { class: "icon chevron", view_box: "0 0 24 24",
            path { d, fill: "none", stroke: "currentColor", stroke_width: "2.5", stroke_linecap: "round" }
        }
    }
}
