# KeyStream / PS5RemoteKBM production handoff

This document is for the engineer or coding agent taking over maintenance of the
personal Windows client. It records the current production contract, how the app
works, what has actually been verified, what remains uncertain, and where to look
before changing the stream or network stack.

## 1. Product and repository of record

- Product name in the current UI: **KeyStream**. Repository/project name:
  **PS5RemoteKBM**.
- It is a native Windows x64 keyboard/mouse fork of
  [chiaki-ng](https://github.com/chiaki-ng/chiaki-ng), not a wrapper around Sony's
  app. The UI is Qt/QML, native orchestration is C++, and the transport/Remote
  Play implementation is the C `libchiaki` stack.
- Public repository: [FN1ORM/PS5RemoteKBM](https://github.com/FN1ORM/PS5RemoteKBM).
  Personal production branch: `personal/native-kbm`. `origin` is the upstream
  `chiaki-ng/chiaki-ng` remote; `personal` is the user's public repository.
- State recorded for this handoff: `ab0f4291e787b61ecc9bfe35e0d39daa98b4a3c2`,
  tagged `kbm-2026.11.30-adjustable-triggers`. This is the last shipped snapshot
  visible in this checkout. Check `git status`, remotes, and tags before work;
  do not assume a stale checkout is current.
- `AGENTS.md` is an operational instruction for production maintenance. It names
  `dist/PS5RemoteKBM-win-x64` as the current installed bundle, requires staging
  and verifying builds before replacing it, calls for pushing verified updates
  to `personal/native-kbm`, and requires a `kbm-*` tag for each shipped build.
  It also requires no-reply Git metadata and excludes secrets/logs/crash dumps,
  local settings, and personal paths from Git or release packages.
- The product is an unsigned personal development build and is not endorsed or
  certified by Sony. Preserve all chiaki-ng and third-party license notices when
  modifying or distributing it.

## 2. Current user setup and acceptance status

The owner reports these successful real-console outcomes:

- PSN login/token creation, console listing, and manual PS5 registration by its
  Link Device PIN have succeeded.
- A remote PS5 in another city was registered and controlled over a Tailscale
  subnet route through an Android phone on the PS5's LAN.
- PSN Remote Play without Tailscale later worked for days from another Wi-Fi.
  Video, audio, keyboard/mouse input and games have worked. It has not been
  proven to work from every client or console network.
- Picture quality was raised to a high configured bitrate, and occasional frame
  and packet loss remained. The owner saw much lower measured stream bitrate in
  static scenes; this is not itself proof of a line-rate bottleneck.
- Fullscreen capture with OBS Game Capture and Window Capture froze for this
  owner. OBS Display Capture worked. Treat Display Capture as the known working
  capture path unless a change is tested on the owner's machine.
- A controller, microphone shortcut, stream menu, watch-only mode, input mapping,
  FPS overlay, picture/stream controls, and adjustable keyboard trigger pull
  controls exist. See `README-KBM.md` and the app's offline manual for the user
  contract.

Automated checks are useful but do not count as console acceptance. The last
documented Windows run had seven CTest suites passing. The release notes and
acceptance checklist distinguish owner-reported tests from tests not performed
by the assistant. Continue that distinction; no synthetic test proves PSN/NAT
compatibility, real game feel, hardware decoder compatibility, sustained FPS,
or end-to-end latency.

## 3. Architecture map

| Area | Main files | Responsibilities |
|---|---|---|
| Main app and UI | `gui/src/qml/Main.qml`, `MainView.qml`, `StreamView.qml`, `SettingsDialog.qml`, related QML | Navigation, console cards/routes, settings, connection progress, stream menu, input overlay, display/capture UI |
| Qt backend and app state | `gui/src/qmlbackend.cpp`, `gui/src/qmlmainwindow.cpp`, `gui/include/qmlbackend.h` | Exposes settings/hosts/commands to QML, host discovery, process/window lifecycle, persistent application settings |
| Streaming session | `gui/src/streamsession.cpp`, `gui/include/streamsession.h` | Session setup, controller-state composition, stream events, audio, video callbacks, PSN start/cancel and UI state |
| PSN traversal and RUDP | `lib/src/remote/holepunch.c`, `lib/src/remote/rudp.c`, `lib/src/session.c`, `lib/src/ctrl.c` | PSN signaling, STUN/candidates, control/data NAT traversal, RUDP registration/control, session request and media configuration |
| Media | `lib/src/videoreceiver.c`, `lib/src/takion.c`, `lib/src/ffmpegdecoder.c`, `lib/src/frameprocessor.c` | Packet/FEC/reordering, video decode and frame/stat processing; audio modules are adjacent under `lib/src` and GUI audio lives in `streamsession.cpp` |
| Windows input fork | `gui/include/kbmengine.h`, `gui/include/kbmprofiles.h`, `gui/src/kbminput.cpp`, `gui/src/kbmcontrolmap.cpp` | Raw keyboard/mouse mapping, mouse-to-stick response, safe arm/release, profiles, partial trigger values and local test UI |
| Windows credential protection | `gui/src` DPAPI helpers and PSN/account/registration code | Current-user DPAPI protection for sensitive token/registration values; separate app settings namespace |
| Tests | `test/` | Protocol/library tests and fork tests such as `kbmengine`, `kbmprofiles`, QML and AV init. Check CMake/CTest list for exact current suites. |
| User-facing docs | `README-KBM.md`, `docs/kbm/user-manual.md`, `docs/kbm/user-manual.html`, `docs/kbm/vpn-registration.md` | Product setup, controls, routes, troubleshooting and limits |

Key flow for a stream: QML asks the backend to connect to a selected host; the
backend builds `ChiakiConnectInfo`; `StreamSession` initializes PSN traversal if
the selected host uses PSN, then starts `chiaki_session`; `libchiaki` negotiates
the console session and video profile; datagrams feed Takion/RUDP and the AV
receiver; decoded frames reach the Qt/libplacebo rendering path; controller
reports and audio/mic operations travel through the session control/audio paths.
Keep UI state changes on Qt's expected thread and preserve existing cleanup and
input-neutralization behavior on every cancellation/disconnect path.

## 4. What “registered” and “connected” mean

These are independent operations:

1. **Registration/pairing** authorizes a client/PSN account relationship and
   creates local console credentials. Manual PS5 registration uses the actual
   PS5 LAN IP and the current eight-digit Link Device PIN. PSN automatic
   registration is an existing library feature exposed by this fork but still
   depends on Sony/account/console/network acceptance.
2. **Reachability** is how this PC sends packets to the PS5 now. It can be local
   LAN discovery, PSN traversal, or a manual private IP routed through VPN.
3. **Streaming** begins only after the control path and data/media path are both
   established. Successful PSN authorization, a registered console card, or a
   live control connection does not prove the media path works.

Do not ask the owner for PSN passwords, full OAuth redirect URLs, OAuth tokens,
console registration keys, Link Device PINs, or an exported settings profile.
Enter secrets only in the app or Sony's login page. The token flow is delegated
to the browser; the final short-lived redirect URL is pasted into the app. The
token is used to contact Sony PSN signaling services and is stored locally. The
app does not require a custom KeyStream auth server. Tokens can refresh
automatically until Sony requires a fresh login.

Windows credential values use current-user DPAPI under a separate PS5RemoteKBM
settings namespace. Encrypted exports are not portable to another Windows user
or PC. On a new PC, sign in and pair again. Error logs are partly redacted but
may still reveal device names, local/public network metadata, or console IDs.
Inspect and sanitize before sharing. Never commit logs or settings.

## 5. How PSN Remote Play works here

The PSN option is an **initial rendezvous/signaling method**, followed by a
direct UDP path. It is not a Sony media relay and it does not make arbitrary NATs
traversable:

1. The client uses the saved PSN OAuth token to open the PSN push/signaling
   WebSocket and create a remote-play session. It identifies a registered
   console by its PSN device ID and the account ID.
2. Client and console exchange offers/candidates using PSN signaling and STUN,
   local and (where supported) guessed candidates. The protocol uses IPv4 for
   PS5 Remote Play in the current upstream documentation.
3. Each side must send/receive UDP packets in a pattern permitted by both NATs
   and firewalls. Hole punching works for many, but not all, network pairings.
4. Control and media/data traversal are separate stages. Once the control path
   is ready, the session performs registration/session-control requests; a
   separate data offer/path is then needed for the actual video/audio stream.
5. When the data path is ready, the console and client negotiate the stream
   profile, then audio/video/controller traffic flows over the established
   transport. PSN is not carrying every video frame.

This explains why the same setup can work one day and fail another with no
intentional settings change. Public address/port mappings, NAT filtering, ISP
CGNAT, Wi-Fi/router state, firewall state, route choice and Sony signaling can
change independently of a user's visible Wi-Fi configuration. A successful
control exchange can coexist with a failed data exchange.

### Real incident in the latest available local diagnostics

On the user's 2026-12-17 recording, the UI remains at “Connecting to the
console…”. Six session logs from that day's attempts show the same sequence:

- PSN WebSocket/session signaling starts.
- Control hole punch succeeds; the log says the console was successfully
  registered for Remote Play and `Ctrl connected`.
- Data hole punch starts.
- `wait_for_notification` times out waiting for the console's **OFFER** message,
  then the data hole punch fails. No video decoding or stream bitrate stage is
  reached.

So for that incident, re-entering the OAuth redirect or changing stream quality
was not the evidence-based first fix. It is a PSN console-to-client data offer
signaling timeout. The logs also report UPnP discovery timeout and no PS5 IPv6
support. Those are context, not the observed fatal point: the control path
succeeded after those warnings. The trace does not prove whether the cause was
PSN signaling, a stale console/session state, an endpoint/NAT mapping change, or
a route/firewall policy. Don't state one exact cause without a controlled test.

The relevant implementation is `gui/src/streamsession.cpp` around
`ConnectPsnConnection`, `lib/src/session.c` around “Punching hole for data
connection”, and `lib/src/remote/holepunch.c` around
`chiaki_holepunch_session_punch_hole`. The earlier November registration incident
was different: its control candidate timed out before PIN registration. Do not
conflate these two failure boundaries.

### PSN troubleshooting ladder

For an OFFER timeout, keep tests small and record each result:

1. Cancel the spinner cleanly with Escape. Exit KeyStream, fully power the PS5
   off (not Rest Mode), wait briefly, then retry once after it is awake and no
   old Remote Play session remains. Do not re-register or recreate the PSN token
   unless logs show authentication/token failure.
2. Preserve one known-good client network and change one factor per attempt.
   Compare Tailscale disabled versus enabled only when the chosen connection
   route would otherwise use a private Tailscale address; PSN itself and a
   Tailscale subnet route are different paths.
3. Test the laptop on another Wi-Fi/mobile hotspot. If that works, the client
   network/NAT/route is implicated. If it does not, that still doesn't prove the
   PS5 network because a PSN signaling or console-state failure can be shared.
4. If the official PlayStation Remote Play client works at the same time from
   the same laptop network, while KeyStream fails at the data offer, capture a
   sanitized log and compare protocol behavior. If both clients fail, focus on
   PS5 state, home network/ISP NAT, and PSN signaling. This is a differential
   test, not proof that the implementations use identical internals.
5. Keep the working manual IP/VPN route as fallback. A `/32` subnet route to the
   current PS5 address through an always-on gateway on the PS5 LAN was tested by
   the owner. The phone/gateway must stay online for that path. That route is not
   needed while a direct PSN path succeeds.
6. If collecting diagnostics, preserve the full local log privately, but share
   only a redacted copy. Record timestamp/time zone, app tag, selected route,
   broad network type, console awake/session state, exact stage and whether the
   official client works. Do not attach config backups or raw credentials.

Port forwarding should remain a considered last-resort fallback, not a default
fix. It needs control of the console-side router, stable PS5 LAN addressing,
correct protocol/ports, and a public IPv4 mapping; CGNAT can prevent it. Do not
turn off Windows Firewall globally. Any narrow firewall/NAT change requires
evidence and explicit owner participation.

## 6. Network and picture-quality research

### Throughput is not a speed-test score

- Sony says Remote Play needs at least 5 Mbps upload and download and recommends
  at least 15 Mbps each way for best performance. This is a general minimum and
  recommendation, not a guarantee that this fork will sustain a selected bitrate.
- The configured stream bitrate is a requested/maximum encoding target for the
  console session, not a command to fill the internet pipe. Static menus may
  encode far below the target. The app's measured rate is actual received video
  traffic averaged over its measurement window; compare motion-heavy gameplay,
  not a static PS5 menu. A 100 Mbps speed test measures a short bulk transfer,
  not jitter, packet reordering, UDP loss, sustained upstream, PS5-side upload,
  or the route between the two endpoints.
- High requested bitrate can expose loss or jitter; lowering it can make a
  stream steadier without improving the underlying path. Diagnose packet loss,
  FEC/reorder failures, decoder drops, render drops, decode load and end-to-end
  latency separately. Do not label all visible glitches “network loss”.
- Owner's prior high-quality logs showed intermittent Takion AV reordering/FEC
  failures and keyframe recovery, with occasional decoder/render symptoms in
  some sessions. Those are observations from those sessions only, not a current
  benchmark or universal diagnosis.
- Best controlled network experiments: wire the laptop and PS5 to their routers
  where possible; otherwise use 5 GHz Wi-Fi with good signal; stop competing
  uploads/downloads; compare on/off peak times; inspect router queue/bufferbloat;
  compare another client ISP; capture app logs and Tailscale route status only
  when Tailscale carries the stream. Use matching quality settings. Avoid
  simultaneously changing bitrate, codec, Wi-Fi band and VPN.

### Tailscale is a different path

When streaming to the saved PS5 private IP through Tailscale, Tailscale carries
the application packets. Its peer may be `direct`, `peer-relay`, or `relay`/DERP.
Direct normally has the best throughput/latency; relaying can reduce both.
Check `tailscale status` or `tailscale ping` while traffic is active. A successful
ping to the Android gateway only proves that peer path is reachable; the
advertised PS5 subnet route, approval, access policy, forwarding, return SNAT,
and PS5 IP must also be correct.

When the selected host uses PSN, do not assume Tailscale is the stream bottleneck.
Check Windows route selection and the exact selected host entry. Tailscale may
still alter routing if the PS5 private route is selected, an exit node is used,
or a route overlaps, but a PSN host uses the PSN hole-punch setup described above.

### P5M comparison

The owner's referenced [P5M v0.3.0-beta release](https://github.com/beecrepaldi-afk/P5M/releases/tag/v0.3.0-beta)
says its Quest application supports bitrate **up to 100 Mbps** and adjustable
automatic bitrate. That is a product capability/cap statement; it is not public
evidence that every session averages 100 Mbps, nor a controlled comparison with
this Windows client. The device, decoder, refresh rate, transport, encoder
behavior and use case differ. Do not infer KeyStream should draw 100 Mbps from a
100 Mbps speed test. If benchmarking it, compare measured received Mbps during
the same high-motion scene and note resolution/FPS/codec and network path.

### Research-backed improvement priorities

1. **Observability first:** expose connection phase (PSN auth/session, control
   offer, data offer, data candidate, stream start), elapsed time and a distinct
   terminal error. Preserve causal logs. The latest incident shows generic
   “Connecting” hides a specific missing data OFFER.
2. **Separate setup failure from media degradation:** counters for control/data
   setup, received packets, reorder queue, FEC recovered/failed, video decode
   errors, keyframe requests, decoder queue drops, render drops and measured
   bitrate should have clear scopes. Avoid treating a PSN signaling timeout as
   packet loss.
3. **Connection retries:** evaluate a bounded retry only for transient PSN
   signaling timeout, with cancellation, backoff, fresh session IDs and thorough
   cleanup. Do not blindly repeat a failed data offer forever; it may burden PSN
   or leave console sessions stale. First test whether official behavior retries
   and whether old sessions are deleted correctly.
4. **NAT traversal research:** inspect current upstream chiaki-ng fixes/issues
   before editing candidate order, port guessing, STUN lifetime or timeouts.
   Test known NAT types or reproducible networks; an arbitrary longer timeout
   doesn't fix a missing console offer and could merely slow failure reporting.
5. **Media recovery:** tune FEC, jitter/reorder windows, recovery keyframe logic
   and buffer limits only against repeatable packet traces and gameplay tests.
   More buffering may trade latency for fewer visible glitches. Validate H.264
   and HEVC separately and keep a fast low-quality diagnostic profile.
6. **Codec/decoder path:** inspect hardware decode support on the target Intel
   GPU/driver and collect CPU/GPU frame times. Do not claim that renderer choice,
   software decode, or more bitrate repairs an upstream missing UDP offer.
7. **Relay alternative:** PSN rendezvous itself does not relay media. A real
   always-on relay would require a separate service/client transport, NAT-safe
   protocol, authentication, encryption, operations and substantial egress
   bandwidth/cost. It is a new product architecture and security surface, not a
   small toggle. The established fallback today is routed VPN (owner has used
   Tailscale) or, if network allows and owner accepts it, manual forwarding.

## 7. Existing product behavior to preserve

- The app is keyboard/mouse-first. F1 arms capture; Escape releases; focus loss,
  minimize, close and relevant UI transitions neutralize input. Re-arming after
  release is intentional to avoid stuck controls.
- Mouse drives a right-stick emulation. It is not native PC mouse aim: game aim
  acceleration, deadzones and turn-speed limits still apply. Do not alter this
  path casually; the owner specifically likes its feel.
- Controller input is supported and input mappings are local profiles. R3 must
  reach the console as R3 and must not open the app mapping screen while a game
  is focused. Mapping and stream shortcuts need clear focus/context handling.
- Keyboard trigger-pressure actions are one adjustable key per trigger, with a
  configured pull percentage. Mouse trigger actions remain separate full pulls.
- The microphone shortcut defaults to apostrophe and is configurable. Confirm
  shortcuts do not conflict with game input when keyboard capture is armed.
- FPS overlay is toggleable and drawn outside the video compositor to avoid
  contaminating/corrupting PS5 video pixels. Streaming overlay/menu and Watch
  only are app UI; remember user strongly prefers an immersive clean view.
- Picture/stream settings have local and remote PS5 profiles. Current standard
  PS5 profile selectors expose up to 1080p and 30/60 FPS; check UI/source before
  promising any resolution above that. Bitrate is configurable independently.
- The app had GPU renderer swapchain/display issues and a frozen image after
  disconnect in earlier versions. Fixes were made; preserve framebuffer/renderer
  teardown and validate disconnect/reconnect and fullscreen transitions.
- F11 is the tested user escape from a bad fullscreen presentation state. OBS
  Display Capture is the reported working capture mode for fullscreen. Do not
  reintroduce a persistent top-right overlay or pink/magenta low-network tint.

## 8. Build, test, install and publish

Read `AGENTS.md` and `docs/kbm/build.md` first. The supported Windows build uses
MSYS2 MINGW64, GCC, CMake/Ninja, Qt 6, libplacebo, FFmpeg and bundled/submodule
dependencies. `scripts/build-kbm-windows.sh` configures, builds, runs CTest and
deploys. It defaults to `build-kbm`, two jobs, and the existing install folder;
**stage elsewhere first** so the installed good build stays intact until the new
one is checked. The known session build used MSYS2/Qt6/FFmpeg; see the build guide
and package provenance for exact versions rather than relying on rolling package
names alone.

Representative commands in an MSYS2 MINGW64 shell:

```bash
git status --short --branch
git submodule update --init --recursive
KBM_BUILD_DIR=build-kbm-stage KBM_DEPLOY_DIR=dist/PS5RemoteKBM-stage \
  KBM_BUILD_JOBS=2 bash scripts/build-kbm-windows.sh
```

Review test output, launch the staged portable exe with the complete dependency
folder, inspect the UI, and run relevant local tests. Never run tests against a
live remote console without the owner's participation. Keep user data and active
session logs outside Git. For a shipped app build, preserve the old exe/bundle,
replace `dist/PS5RemoteKBM-win-x64` only after staging verification, package with
`scripts/package-kbm.py`, inspect the source/dependency/portable archives and
SHA256 list, then commit and push. The archive script includes only Git-tracked
source plus the named used submodules and rejects a deployment directory outside
`dist`.

Before publishing:

1. `git diff --check`; inspect `git diff` and `git diff --cached`.
2. Verify tests, staged app launch, architecture/dependency closure, source
   provenance, notices and package contents.
3. Search staged files for credentials, PSN IDs/URLs, console PINs/keys, logs,
   local user paths and config data. Do not include local builds in Git.
4. Use a GitHub no-reply author/committer address. Push the personal branch to
   `personal/native-kbm`; keep `origin` as upstream. For an app shipped to the
   user, create a `kbm-*` tag and ensure a GitHub Release includes the fresh
   portable ZIP plus matching source/dependency archives and checksums. A docs
   only commit does not need a new shipped-build tag.
5. Verify remote branch/tag and release assets after push. Never claim an upload
   succeeded from local command success alone.

The product is AGPLv3-based with upstream's documented OpenSSL exception and
third-party licensing. Preserve attribution/notices and complete corresponding
source. Consult `COPYING`, `COPYING.OpenSSL` if present, `THIRD-PARTY-KBM.md`,
`LICENSES/`, submodule licenses and `docs/kbm/build.md`. Do not strip upstream
notices or ship source that does not match the executable.

## 9. Diagnostics and production hygiene

- Windows session logs are under `%APPDATA%\PS5RemoteKBM\PS5RemoteKBM\log`.
  Do not commit them. Extract only timestamps, phase labels, error text and
  counters needed to explain a bug; redact hostnames, account/device identifiers,
  tokens, URLs, public addresses and other personal details before sharing.
- First establish the exact failure boundary. Read from session start through
  terminal error, not only the final line. Search for WebSocket/auth/session,
  control offer, data offer, candidate checks, RUDP/registration, stream start,
  decoder, FEC/reorder and disconnect events.
- Record app commit/tag, Windows/GPU driver, renderer/decoder, selected host
  route (local, saved IP/VPN, or PSN), broad ISP/Wi-Fi/Ethernet state and whether
  an official client test works. Never infer “network speed” from a speed test
  without route, direction, packet-loss and timing evidence.
- User-visible connection diagnostics should be actionable and bounded. Avoid
  shell invocation with interpolated user input. Existing F4 uses read-only
  Tailscale CLI checks with bounded execution; keep it read-only and local.
- For transport changes, create deterministic unit tests and where possible
  replay sanitized packet/log cases. Then arrange owner-assisted real PS5 tests
  across PSN and VPN routes. Do not claim the customer issue is fixed until the
  relevant real route is retested.

## 10. Useful references

Primary/local sources:

- `AGENTS.md` — production repo/build/publish rules.
- `README-KBM.md` — current user-facing quick start and controls.
- `docs/kbm/user-manual.md` and `.html` — complete offline manual.
- `docs/kbm/build.md` — toolchain and reproducible-ish Windows build path.
- `docs/kbm/test-results.md`, `docs/kbm/acceptance.md`,
  `docs/kbm/release-2026-11-07.md` — evidence, gaps, and owner test checklist.
- `docs/kbm/phase-1-research.md` — original architecture/licensing decisions
  and alternatives research (2026-11-05).
- `docs/kbm/vpn-registration.md` — Android/PC Tailscale subnet routing and
  manual registration alternative.

External research references:

- [chiaki-ng remote connection documentation](https://chiaki-ng.github.io/chiaki-ng/setup/remoteconnection/)
  says PSN is signaling/rendezvous for UDP hole punching, is IPv4-only for PS5
  in the documented implementation, and that not every NAT/network supports it.
- [chiaki-ng issue #470](https://github.com/chiaki-ng/chiaki-ng/issues/470)
  describes why symmetric/restrictive NAT can defeat predicted UDP mappings.
- [Sony Remote Play troubleshooting](https://www.playstation.com/en-us/support/games/ps4-remote-play-connection-troubleshooting/)
  gives the 5 Mbps minimum and 15 Mbps recommended upload/download figures and
  advises 5 GHz Wi-Fi/wired testing. This does not certify KeyStream performance.
- [Tailscale connection types](https://tailscale.com/docs/reference/connection-types)
  documents direct UDP, peer relay and DERP paths; inspect actual status instead
  of assuming which path is in use.
- [P5M v0.3.0-beta release](https://github.com/beecrepaldi-afk/P5M/releases/tag/v0.3.0-beta)
  advertises bitrate up to 100 Mbps. Treat this as a feature cap, not a measured
  or comparable average bitrate benchmark.
- `docs/kbm/phase-1-research.md` lists inspected `keyboard-ds5`, `pyremoteplay`,
  `ps5upload`, REA and Tailscale material. No Sony binary was analyzed, no
  reverse-engineering result is claimed, and no code from those projects should
  be copied without a new license/provenance review.

The most important production principle: preserve a known-good build, identify
the exact stage that failed, and make claims only at the level supported by the
code, logs and owner-observed hardware tests.
