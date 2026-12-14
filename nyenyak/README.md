# Nyenyak

The smartphone app for the sleep-optimizer rack node. It is a client-side Dioxus 0.7 web app compiled to Wasm.
The rack node (ESP32-S3, `../rack_node`) serves it from its FAT partition together with a small JSON API
(`GET /api/state`, `POST /api/set/<key>`). The app only ever sends the alarm time and the wake dismiss.

## Workspace

```
nyenyak/
├─ deploy.sh          # release build -> gzipped files in ../rack_node/data
├─ screenshots/       # 390×844 screenshots of every screen
└─ packages/
   ├─ web/            # the deliverable: the web app the rack serves
   ├─ ui/             # screens, illustrations, texts and the stylesheet
   ├─ desktop/        # template crate, unused (no longer builds)
   └─ mobile/         # template crate, unused (no longer builds)
```

### web

```
web/
├─ index.html         # page template: viewport, home-screen app tags, manifest link
├─ Dioxus.toml        # title, wasm-opt level, no Brotli pre-compression (the rack serves plain HTTP)
├─ icon.svg           # source of the app icons in public/
├─ public/            # copied as is: manifest.webmanifest, icon-180/192/512.png
└─ src/
   ├─ main.rs         # launch, picks Splash / Home / Alarm / Wake, the connection banner
   ├─ api.rs          # the only file that knows the URLs: get_state(), post()
   └─ poll.rs         # polls /api/state every 5 s, flags the data stale after 15 s
```

### ui

```
ui/
├─ assets/style.css   # the whole design
└─ src/
   ├─ state.rs        # the fields of /api/state the app reads
   ├─ text.rs         # every visible string and the state -> sentence mappings (tests in text/tests.rs)
   ├─ icons.rs        # inline SVG illustrations
   ├─ home.rs         # greeting, room card, status cards, alarm card
   ├─ alarm.rs        # the alarm screen
   ├─ wake.rs         # splash and the wake-up screen
   └─ button.rs       # the save/dismiss button with spinner and error
```

## Run it on your laptop against the real rack

```fish
NYENYAK_API=http://<rack-ip> dx serve -p web --platform web
```

Open the address dx prints (usually http://127.0.0.1:8080). Without `NYENYAK_API` the app calls `/api/...` on the
server that served it, which is what happens on the rack. Leave out the trailing slash of the URL.

## Check

```fish
cargo test -p ui
cargo clippy -p ui --all-targets
cargo clippy -p web --target wasm32-unknown-unknown
cargo fmt -p ui -p web
```

## Build and deploy to the rack

```fish
./deploy.sh
cd ../rack_node && ~/.platformio/penv/bin/pio run -t uploadfs
```

`deploy.sh` makes a release bundle, replaces `../rack_node/data/` with it, gzips every file and prints the sizes.
`uploadfs` writes that folder to the rack's FAT partition over USB; settings in NVS are kept. Upload the firmware
(`pio run -t upload`) separately when the firmware changed.

After a new upload, a phone that already has the app picks up the new version the next time it opens it:
`index.html` is never cached, and the other files have new names on every build.

## Open the app

The phone must be on the same Wi-Fi network as the rack. Give the rack a fixed IP (a DHCP reservation for its MAC
in the router), because the app is opened by IP.

1. On the iPhone, open `http://<rack-ip>/` in Safari.
2. Share → **Add to Home Screen**. The moon icon opens it full-screen like an app.

If the page says "Web app not uploaded yet", run `./deploy.sh` and `uploadfs` (above). The JSON behind the app can
be checked with `curl http://<rack-ip>/api/state`.
