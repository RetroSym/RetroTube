# RetroTube

A native YouTube client for the Nokia 808 PureView (Symbian Belle, 360x640 touch), written in
Avkon C++98 and built with the S60 3.2 SDK (CSL GCCE, gcce urel). No Python, no relay server,
no PC needed at run time.


Unofficial hobby client for personal use, not made or endorsed by YouTube. It can stop working
when YouTube changes.

## Features

- Drawn by the phone's graphics chip (OpenGL ES 2): swiping Home, Subscriptions and You pages, a
  16:9 cover flow, search with suggestions, channels and playlists, a small player at the bottom.
- Home works without an account: this week's most watched videos, with the chips Popular, Music,
  Trailers, Gaming, News, Sports, Comedy and Tech.
- Watch screen: the video on top, title and description, channel row with Subscribe, like and
  dislike, comments under the video, Up next with autoplay.
- Streams while it loads and seeks while playing; quality picker (360p first), portrait and full
  screen landscape playback, sound-only background play with the volume keys, sleep timer.
- Downloads videos to the memory card (`F:\YT`) under the video's name, asks for the resolution first (up to 720p)
  and shows the progress in You > Downloads.
- Optional sign-in with a `cookie.txt` from your browser for your own feeds.
- Picks a working access point by itself (tries each saved connection in turn).
- Logs to `E:\retrotube_log.txt` (F: or C:\data\ without E:) to help find problems.

## Requirements and install

- Nokia 808 PureView or another Symbian Belle phone with a 360x640 touch screen. Non-touch
  phones such as the N79 and N82 cannot use it. For those there is
  [RetroTube S60v3](https://github.com/RetroSym/RetroTube-S60v3).
- Install `RetroTube-<version>.sis` from the releases page to E:. It is self-signed:
  allow installs of all software in App. mgr. settings.
- Optional sign-in: put your browser's youtube.com cookies in `cookie.txt` (Netscape format)
  in `E:\Data\RetroTube\` on the phone (`F:\Data\RetroTube\` on a phone without an E: drive),
  then You > Sign in. The app never writes the cookie to its log.

## Version history

Current version: 0.5.12, tested on a Nokia 808 on 2026-12-27.

- 0.5.12: the screen stays bright while a video plays or
  loads. Paused or in the background, the phone's own light timeout counts again.
- 0.5.11: raising the phone upright turns the screen back to portrait. Before, it had to lie flat for
  that. Lying flat now keeps the screen as it is. About in Settings stays open until a tap or a key.
- 0.5.10: videos that stopped with "The phone cannot play this video (-12017)". The phone was short
  of graphics memory, which the video decoder shares with the app's own screens. RetroTube now keeps
  fewer pictures there, 360p no longer picks an 854-pixel stream for wide films, and if the error
  still comes it goes on in the next lower quality. Phones with less than 64 MB of graphics memory
  get smaller pictures (not tested on such a phone yet). The log has `gpu mem` lines.
- 0.5.5: a downloaded file is named after the video (0.5.4 tried this, but the rename failed on the phone).
- 0.5.3: a cross, or Cancel download in the menu, stops a download. Subscriptions says how to
  sign in when there is no valid cookie. A saved video shows its real resolution, also odd
  heights such as 676p. Up to four server connections stay open, which removed stalls of
  9 to 19 seconds.
- 0.5.2: a progress bar for each download in You > Downloads. One slow picture no longer holds
  back the others, and watching a video no longer breaks its own download.
- 0.5.1: Home without an account, a resolution question before each download, line breaks in
  descriptions, missing pictures are asked for again, installer named `RetroTube-<version>.sis`.
- 0.5.0: a new look drawn by the graphics chip. On the 808 lists run at about 60 frames per
  second and the average over a session is 42 to 50; the turn to full screen stops the picture
  for about 0.7 s. An empty file `nogpu.txt` in `\Data\RetroTube\` brings back the older screens.
- 0.4.8: Exit closes the app, storage on E:, F: or C:, no thumbnails in the phone's Gallery,
  offline mode, search in the downloads.

Older versions: 0.1.0 ran on the 808 (search and watching). 0.2.0 streams while it loads and
seeks while playing. 0.3.0 looks like the Android YouTube app: a new icon, big 16:9 video cards
with the channel picture on Home, Subscriptions, search and channels, 16:9 rows in playlists and
the library, round channel pictures, and the Home / Subscriptions / You tabs. 0.4.0 does the same
for the watch screen: the video on top with thin auto-hiding controls and a red seek line, then
the title, views and age (a tap shows the description), the channel row with Subscribe, a row
of round buttons (like / dislike, download, background play, save, quality, sleep timer), the
comments box and Up next with the autoplay switch. Its icon file has a new name so the phone
shows the new icon instead of a cached one. 0.4.1 draws smooth (anti-aliased) circles, rounded
corners and icons, takes video thumbnails from the 480 x 360 picture and scales them smoothly,
and keeps the controls off the video: in portrait they are a row under it, in full screen they
show only while paused (a tap pauses or plays). 0.4.2 gives the portrait video controls more room:
the seek line with the times under it, then a spaced row with a big round play button, back 10 s
and next, drawn with the same smooth painter as the rest of the app. 0.4.3 fixes "No network
connection" on Wi-Fi: when an access point does not start, it tries the next one (the phone's
active connections, the last one that worked, every saved Wi-Fi network, then mobile data),
skips the Easy WLAN search entry, and retries after 20 s instead of 60 s. 0.4.4: the 0.4.2 log
showed the real failure, RConnection::Open returning -4 (no memory) on every request, so the app
now reconnects to the socket server and tries again, and logs the phone's free RAM if it still
fails. 0.4.5: in full screen a tap no longer pauses; it shows the controls over the picture for
4 s while the video plays on (pause is on them, another tap hides them), and the comments open
in the list under the video, with a close button, instead of a separate page that stopped the
video; the comments box shows the count and the first comment once they are loaded. 0.4.6: Home loads by itself at start with cookie.txt
in place (the first page asked for it before the start had read the cookie, so it showed the
sign-in hint until Retry), and when Home fails on a network error it tries again by itself after
8, 16 and 24 s. 0.4.7: new app UID 0xE7A3D50E, because 0xE7A3D509 already belonged to another app
(RetroGallery). Remove RetroTube 0.4.6 or older from the phone before installing 0.4.7.
0.4.8 brings over RetroYTM 0.2.35's fixes: Exit closes the app (it used to stay open), the app's
data goes to `\Data\RetroTube\` on E:, else F: (phones without E:), else C: with small caches,
thumbnails are cached as `.rytn` files so the Gallery no longer lists them, Settings has an
Offline mode (no network at all, start on the downloaded videos), the search button on the
Downloaded videos page searches them by title and channel, and the "Offline: no network" note
shows at most once a minute.
The phone test list is `native-app/TEST.md`.

- `native-app/core/` portable C++98: JSON, InnerTube requests and parsers (`ytv`), the
  fragmented-MP4 H.264 + AAC joiner (`mp4`), plus RetroYTM's `ytm`, `hls`, `id3`, `translit`.
- `native-app/gpu/` the OpenGL ES 2 user interface: pages, cover flow, watch sheet, text and icon drawing.
- `native-app/tests/` host tests: `cd native-app/tests && sh run.sh` (g++ -std=gnu++98 -Wall).
- `native-app/tools/mp4join.cpp` the joiner and `mp4window.cpp` the window cutter as PC tools.
- `native-app/symbian/` the app: RetroYTM's native UI, net (RetroTLS), audio player and
  cache, plus `vfetch` (gets a video: /player, then streams it: video and audio range pieces
  side by side, cut into short moov-first MP4 "windows" at keyframes, each played while the
  next one is made; a seek past the downloaded part restarts both streams at the sidx entry.
  Download video still saves one whole MP4), `ui_video` (CVideoPlayerUtility screen, portrait and landscape) and
  `real_model_video` (watch, up next, quality, sound only, downloads, comments, likes).
- `native-app/build.sh` builds and packs `dist/RetroTube-<version>.sis` (self-signed;
  the repo sits next to RetroYTM, retrotls, symbian-sdk and retrosend/tools).
- `tools/` the PC format probe (`yt_formats_probe.py`) and the phone format checks (`TEST-FORMATS.md`).

The signed-in test answers are the owner's own feeds and are not committed; their tests skip
when `native-app/tests/data/fixtures_signed_in/` is absent.

The S60 SDK is not part of this repository (licence).

Parts you can reuse on their own: [ytm-core-cpp](https://github.com/RetroSym/ytm-core-cpp) (the
portable core) and [retrotls-s60](https://github.com/RetroSym/retrotls-s60) (HTTPS for old Symbian).

## Tested and not tested

Tested on the 808 with 0.5.x, without an account: Home and its chips, search, watching, seeking,
comments, full screen, the small player, downloads in 360p, 480p and 720p with queue, progress
and cancel, file names, and watching while a download runs.

Not tested yet:

- Sound-only play and the volume slider in the new screens.
- The signed-in pages (own Home, Subscriptions, library, like) with a live cookie; they were only
  checked against captured answers.
- How smoothly 480p and 720p play.
- `tests/mp4_check.sh` passes with ffmpeg 6.1.1 but reports "decoded frames differ" with the
  newer ffmpeg on the owner's PC. The cause is not known; joined files play on the phone.

## Known limits

- Streaming plays in short pieces, with a short pause when one hands over to the next.
- A video that is already saved cannot be downloaded again in another resolution.
- Emoji, fancy bold letters and characters such as `: | ? *` are left out of file names.
- Comments show the first 20, without replies. There is no Share or Clip, and no speed control.
- A streamed video is not kept; only Download video saves it.

## Support

RetroTube is free. If it is useful to you, you can support its development.

[![Support on Patreon](https://img.shields.io/badge/Support%20on-Patreon-F96854?style=for-the-badge&logo=patreon&logoColor=white)](https://www.patreon.com/c/manojanasuri)

## Credit

If you build on this, a link back to this repository is appreciated.

## License

MIT, see `LICENSE`. RetroTube reuses code from RetroYTM and RetroTLS (same author, MIT).
