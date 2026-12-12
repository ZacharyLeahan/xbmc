# Screensavers on the original Xbox

Open **Settings → Interface → Screensaver → Screensaver mode**. Choose an effect and select **Preview**, or set **Wait time** and leave the dashboard idle. A controller button wakes a graphical effect and returns to the previous screen.

**Gameplay previews** uses the muted Games preview decoder. From Home it opens the all-games wall. From a filtered Games wall it uses the games already displayed. Left and Right change clips, A uses the normal game launcher, Y shows the game on the wall, and B returns. The same browser remains accessible in the Games side menu.

## Idle screensavers and music

Omega calls the idle setting **Screensaver mode**. For music playback, its English (UK) interface uses **Visualisation** and **Switch to visualisation on playback**. [Omega interface strings](../addons/resource.language.en_gb/resources/strings.po) Omega has a separate **Disable screensaver when playing audio** setting. Active video playback inhibits idle activation. MilkDrop and MilkDrop 2 are music visualizations. This Xbox package ships neither visualization. [Omega power handling](port/xbmc/application/ApplicationPowerHandling.cpp) · [Kodi screensaver settings](https://kodi.wiki/view/Settings/Interface/Screensaver) · [MilkDrop](https://github.com/xbmc/visualization.milkdrop) · [MilkDrop 2](https://github.com/xbmc/visualization.milkdrop2)

### Play an MP3 with Stereo levels

Choose **Settings → Player → Music → Visualisation → Stereo levels**, then enable **Settings → Media → Music → Switch to visualisation on playback**. Open **Listen** on Home and select an MP3. The upper bar follows the left channel and the lower bar follows the right. Back returns to browsing while the song continues. Turn off the automatic switch to stay in the browser when starting a song. The phone dashboard also has a Listen section. Select a track there to play it on the Xbox. During playback, choose **Show on TV** to open the Xbox now-playing screen.

To play an album, open an M3U playlist containing one MP3 path per line. The entries can point to files on the Xbox or to MP3 URLs on a LAN HTTP server that supplies the file length and supports byte ranges. Playback advances to the next track when the current one finishes.

**Stereo levels** is built into the Xbox player. The port reads MP3 files with dr_mp3 and sends stereo PCM to SDL. The meters use the same samples delivered to the audio device. [Xbox decoder](port/xbmc/cores/XboxMusic.cpp) · [Credits](LICENSE-CREDITS.md#local-music-playback)

### Physical music visualisation checks

A 128 MiB Xbox played a 48-second stereo MP3 fixture. Its successive six-second sections included left-only, right-only, both channels and silence. A Cam Link recorded the picture and both HDMI audio channels. The upper meter lit for left-only audio, the lower for right-only, and both for stereo. Pause cleared both bars and silenced the output. Resume restored the bars and sound. During encoded silence both bars cleared. Back returned to browsing while the track continued. With automatic switching off, playback stayed at Home. With the visualisation set to None, forcing the music screen showed neither bar during the loud stereo section.

For the navigation-sound check, five alternating Down/Up commands were sent during the same silent passage. With **Only when playback stopped** selected, all five stayed silent. With **Always** selected, all five produced a click in the HDMI recording. Both runs used the same fixture, decoder and sound pack. The idle-only run also produced cursor sounds after the player stopped.

## Effects and source credits

The Xbox adaptations render into a 480 × 270 surface and scale it for display. The renderer requests a new frame after at least 33 ms. This interval is a scheduling target. Desktop shader quality, add-on-specific settings and a measured hardware frame rate are outside the verification below.

The following Omega sources credit Team Kodi and the original authors listed in each implementation. The source links are pinned to the revisions reviewed. All twelve adaptations carry GPL-2.0-or-later notices. [Xbox effects source](port/xbmc/windows/savers)

| Effect | Xbox adaptation | Upstream source and license |
|---|---|---|
| Asteroids | Ship AI, asteroid and bullet simulation with line rendering. | [Source](https://github.com/xbmc/screensaver.asteroids/tree/309afa135b55e3cbe4e43e4921a33958b8982dc9/src) · [License](https://github.com/xbmc/screensaver.asteroids/blob/309afa135b55e3cbe4e43e4921a33958b8982dc9/LICENSE.md) |
| AsterWave | Water-field tension and damping, drawn as a shaded ripple grid. | [Source](https://github.com/xbmc/screensaver.asterwave/tree/9734826e460913693f48fb70d51ebc21e81a9e4a/src) · [License](https://github.com/xbmc/screensaver.asterwave/blob/9734826e460913693f48fb70d51ebc21e81a9e4a/LICENSE.md) |
| BioGenesis | Cell states, rules and palette evolution on a bounded grid. | [Source](https://github.com/xbmc/screensaver.biogenesis/tree/128c9706f0ea529b83421590c947e23ce2b8367a/src) · [License](https://github.com/xbmc/screensaver.biogenesis/blob/128c9706f0ea529b83421590c947e23ce2b8367a/LICENSE.md) |
| CpBlobs | Animated inverse-square metaball field, sampled at reduced resolution. | [Source](https://github.com/xbmc/screensaver.cpblobs/tree/af5e00e8fbe11487b6ddc7e44c6875f14330d034/src) · [License](https://github.com/xbmc/screensaver.cpblobs/blob/af5e00e8fbe11487b6ddc7e44c6875f14330d034/LICENSE.md) |
| Greynetic | Scrolling history of colored rectangles with a bounded box count. | [Source](https://github.com/xbmc/screensaver.greynetic/tree/1466522cbde3d55b3c95e247852b357491749e5a/src) · [License](https://github.com/xbmc/screensaver.greynetic/blob/1466522cbde3d55b3c95e247852b357491749e5a/LICENSE.md) |
| Matrix trails | Falling columns and intensity decay with glyphs reduced from the upstream atlas. | [Source](https://github.com/xbmc/screensaver.matrixtrails/tree/4b5feb0c328c4237a1b476adc6be7e2a89ffcbf1/src) · [License](https://github.com/xbmc/screensaver.matrixtrails/blob/4b5feb0c328c4237a1b476adc6be7e2a89ffcbf1/LICENSE.md) |
| Ping Pong | Ball motion, paddle pursuit and boundary collisions. | [Source](https://github.com/xbmc/screensaver.pingpong/tree/e070c19ef335dfb0a29dba159b1c58c2c4cdf924/src) · [License](https://github.com/xbmc/screensaver.pingpong/blob/e070c19ef335dfb0a29dba159b1c58c2c4cdf924/LICENSE.md) |
| Pyro | Rocket, fuse and shrapnel simulation rendered as particles. | [Source](https://github.com/xbmc/screensaver.pyro/tree/da6819f064b3b2b8cd5d05a0d6bdbb85b74dd3ee/src) · [License](https://github.com/xbmc/screensaver.pyro/blob/da6819f064b3b2b8cd5d05a0d6bdbb85b74dd3ee/LICENSE.md) |
| Stars | Moving star field with perspective projection and trails. | [Source](https://github.com/xbmc/screensaver.stars/tree/f56c233836b86d8843e3c8ea80d1cf7115b3e277/src) · [License](https://github.com/xbmc/screensaver.stars/blob/f56c233836b86d8843e3c8ea80d1cf7115b3e277/LICENSE.md) |
| Lorenz | Animated projection of the Lorenz trajectory credited to Sören Sonnenburg. Alwin Esch ported the reference to Kodi. | [Source](https://github.com/xbmc/screensavers.rsxs/tree/293dccf853a9d9e2c765440c9e78b088561033aa/src/lorenz) · [License](https://github.com/xbmc/screensavers.rsxs/blob/293dccf853a9d9e2c765440c9e78b088561033aa/LICENSE.md) |
| Plasma | Coupled RGB field and rate-limited color evolution credited to Terence M. Welsh. Alwin Esch ported the reference to Kodi. | [Source](https://github.com/xbmc/screensavers.rsxs/tree/293dccf853a9d9e2c765440c9e78b088561033aa/src/plasma) · [License](https://github.com/xbmc/screensavers.rsxs/blob/293dccf853a9d9e2c765440c9e78b088561033aa/LICENSE.md) |
| SpiroGraphX | Moving multi-loop spirograph curves credited to Holmes Futrell. Alwin Esch ported the reference to Kodi. | [Source](https://github.com/xbmc/screensavers.rsxs/tree/293dccf853a9d9e2c765440c9e78b088561033aa/src/spirographx) · [License](https://github.com/xbmc/screensavers.rsxs/blob/293dccf853a9d9e2c765440c9e78b088561033aa/LICENSE.md) |

## Verification and coverage

On a physical original Xbox, the screensaver picker exposed Gameplay previews and Preview started a clip. Back returned to the selected Preview row. In a second run, the controller opened all nine standalone graphical effects through the picker. Two Cam Link frames taken during each preview showed the expected scene changing. For each of the three Really Slick adaptations, a separate xemu run reached the screensaver window from Home after the one-minute idle timer. These runs checked window activation. Their appearance on a physical Xbox is still unverified. A separate 320-frame test exercised each of the twelve simulations on the development PC.

ShaderToy requires an executable fragment-shader pipeline. The Xbox effects window currently draws a software-generated surface. The remaining 20 effects in the reviewed Really Slick collection have no Xbox adaptation in this build. [ShaderToy renderer](https://github.com/xbmc/screensaver.shadertoy/blob/354af77253fa0aa93fa61e267c9c736900b20147/src/main.cpp) · [Really Slick source inventory](https://github.com/xbmc/screensavers.rsxs/tree/293dccf853a9d9e2c765440c9e78b088561033aa/src)
