# Testing the configurator locally

One bundle serves four domains and picks its behaviour from the hostname
(`src/site.js`). Chrome sends every `*.localhost` name to this machine and treats
it as a secure context, which Web MIDI and Web HID both need. So
`<real domain>.localhost` gives you that domain's exact behaviour, locally.

## 1. While developing: `npm run dev`

Hot reload. Open the site you want to test:

| Site | URL |
|---|---|
| midiknob.com | http://midiknob.com.localhost:5173/ |
| midiadapter.com | http://midiadapter.com.localhost:5173/ |
| tinyvolumeknob.com | http://tinyvolumeknob.com.localhost:5173/ |
| usbknob.com (everything) | http://usbknob.com.localhost:5173/ or plain http://localhost:5173/ |

`?site=midiknob` (or `volumeknob`, `adapter`, `all`) still works on any host.

The tab title is always the generic one in dev mode, because the per-domain
`<head>` is only stamped in at build time. Use step 2 to check titles.

## 2. Before deploying: `npm run build && npm run preview:sites`

This serves the built `dist-sites/<domain>/` folders, the same files that get
copied to `/var/www/<site>/`, picked by hostname the way nginx does it:

    http://midiknob.com.localhost:4180/

It also applies the Cloudflare WAF allowlist (`/`, `/index.html`,
`/favicon.ico`, `/assets/*.js|css`). Anything else gets a 403, as it would in
production, so a new kind of asset fails here and not on the live site.

## What to check

- **Demo devices.** Without hardware, use the **Demo MIDI** dropdown (knob or
  pot) and **+ Demo Adapter**. The demo devices answer the same SysEx as real
  ones: identity, read/store settings, and live position for the pot.
- **Store round trip.** Change a setting, click Store, then Read from device.
  The setting should survive, and the Store button should stop nagging.
- **Real hardware.** Plug in, click Scan, and allow MIDI (with SysEx) when the
  browser asks. A device belonging to a different site gets a "this belongs on
  ..." link instead of a panel.
- **Titles.** In step 2, each domain's tab title and the description in its
  page source should be its own.
