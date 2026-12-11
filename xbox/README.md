# Kodi 21.3 Omega on the original Xbox

This branch builds on Kodi 21.3 and includes Team Kodi’s [Omega maintenance updates through `f8815ee40f`](https://github.com/xbmc/xbmc/commit/f8815ee40f49a700c047982d752be4b2a61420e2). Use the normal
[Windows build instructions](../docs/README.Windows.md) from the repository root.
Original Xbox builds start in this directory. See the [Games artwork guide](GAMES-ARTWORK.md) for library setup and verification.

The current hardware-tested application uses [XODK](#xodk-application). The NXDK build below provides a comparison target. The [SDK revisions table](../README.md#xbox-sdk-revisions) lists the release and commit used for each build. See the [Kodi4Xbox NXDK roadmap comparison](KODI4XBOX-PARITY.md), [Redux feature progress](REDUX-PARITY.md), [XBMC4Gamers feature progress](XBMC4GAMERS-PARITY.md), [Windows Omega feature progress](OMEGA-PARITY.md) and [Blu-ray encoding settings](BLURAY-ENCODING.md) for tested workflows and remaining gaps.

## Build the Xbox application

Both Xbox build scripts use Python and Pillow (9.2 or newer) to stamp the boot splash with the upstream Omega version and the checked-out fork commit. Install Pillow in the Python environment used by the build (`python3 -m pip install "Pillow>=9.2"`).

From the repository root on an NXDK build host:

    bash xbox/build.sh

To enable the FFmpeg movie formats, supply the Xbox FFmpeg installation:

    bash xbox/build.sh -DKODI_XBOX_FFMPEG_PREFIX=/path/to/xbox-ffmpeg

The script stages sources under xbox/build, uses the NXDK selected by NXDK_DIR,
and generates default.xbe, its companion xiso directory and Kodi.iso in the
corresponding revision-specific build directory. The default SDK and CMake build directories include the NXDK revision so existing comparison packages remain available. The [port notes](port/docs/README.NXDK.md)
give the compiler requirements, patched SDK revision and FFmpeg recipe.

## Movie artwork

Open **Watch → Find movie artwork**, select your movie folder and choose **OK**. The Xbox scans subfolders for AVI, MP4, MPG, MPEG and STRM files. A filename such as `Metropolis (1927).mp4` helps it match the release. When a match is uncertain, choose a title, change the search or skip the movie.

From an existing wall, open **Options → Find movie artwork** to fill missing posters or scan another folder. Kodi checks for a local `<filename>-poster.jpg` or PNG first. A single-movie folder can also use `poster.jpg` or `poster.png`. Online lookup uses the title or IMDb ID and saves the poster in the active Xbox profile. It requires internet access and works without an account or API key. [Stremio Cinemeta catalog](https://v3-cinemeta.strem.io/manifest.json) · [libwebp decoder](https://github.com/webmproject/libwebp)

## Playing a movie from a PC over HTTP

Put a compatible AVI, MP4 or MPEG-2 program stream (`.mpg` or `.mpeg`) on an HTTP server on your LAN that supplies the file length and supports byte-range requests. Save the movie URL on one line in a plain-text file such as `Movie.strm`. Copy that small file to a video source on the Xbox and open it in Kodi. The PC serves the movie data as Kodi reads or seeks. A physical Xbox played and sought through an MPEG-2 clip over the LAN. [Hardware results](tools/xodk-hardware/RESULTS.md#mpeg-program-stream-input)

A 64 MiB xemu guest played a test AVI to the end through this route with stereo audio. [Encoding guide](BLURAY-ENCODING.md) · [Playback measurements](KODI4XBOX-PARITY.md#movie-transitions-and-lan-playback)

## Source layout

Files listed in shared-files.txt come from this checkout of upstream Kodi.
port/ contains the Xbox-only sources, vendored dependencies and Xbox versions
of shared files. Edit the tracked source. prepare.py assembles the source and
asset tree consumed by the Xbox CMake project. This keeps console home-screen
preferences, game launching and playback changes scoped to the Xbox build.

The Xbox sources come from Nikola Antonić’s separately maintained NXDK port and Zach’s earlier playback fork, with the import based on `a899de6518a051a09942229c6cd22e1aaca42195`. Ported files retain their license notices. The MPEG-2 path uses Koos’s decoder with an input adapter in `port/lib/xodk-video`. See the [project credits](../README.md#project-credits) for Team Kodi, the original port, XboxDev/nxdk, XODK and XBMC4Xbox Redux.

## XODK application

The Xbox fork also builds the full Kodi Omega application with XODK 0.1.11,
SDL3 and its OpenGL implementation. Use LLVM 21.1.8, NASM, GNU patch, the matching SDK source
checkout with its lwIP submodule initialized, and a clean FFmpeg n9.1 source tree.

    # Extract the v0.1.11 release archive, then fetch its matching source.
    git clone --branch v0.1.11 --depth 1 https://github.com/kooscode/xodk.git /absolute/path/to/xodk-sources
    git -C /absolute/path/to/xodk-sources submodule update --init third_party/lwip
    export XODK_SDK=/absolute/path/to/installed/xodk
    export XODK_SOURCE=/absolute/path/to/xodk-sources
    bash xbox/xodk/player/build-ffmpeg.sh /absolute/path/to/FFmpeg
    bash xbox/xodk/application/build.sh

With the [v0.1.11 release](https://github.com/kooscode/xodk/releases/tag/v0.1.11),
the retail Xbox opened the mixed-platform Games wall, served FTP and played a local
movie with sound over HDMI. Stop returned to the movie library. The standalone
event check passed all 32 blocked-wait trials in 64 MiB xemu.

Copy the contents of xbox/build/omega-xodk/xiso to a separate application
directory on the console. The NXDK package has its own build directory.
This FFmpeg configuration targets the MPEG-4 Part 2 and MP3 AVI movie library.
On XODK the player uploads the decoder's Y, U and V planes directly. The NV2A samples
the three textures and converts the picture to RGB during rendering. The XODK
FFmpeg recipe restores the 32-bit MMX inverse transform from FFmpeg n4.4 for
8-bit MPEG-4 Part 2 playback on the console's Pentium III processor.

The independent event-runtime smoke test can still be built with:

    make -f xbox/xodk/Makefile XODK_SDK=/path/to/xodk

Launch the probe from a writable Xbox application directory. It writes
`kodi-event-check.txt` beside the executable. A new run replaces the previous
result with a `running=` line before each test phase. If the probe hangs, that
line identifies the last phase entered. A completed run replaces it with the
numeric summary. Check the initial timeout, the
pre-signaled auto-reset case and all 32 wake/reset trials. Each trial waits
until the event reports a blocked waiter before signaling it. The output
includes the longest observed wake time in whole milliseconds.

### Xbox web dashboard and Chorus2 over the LAN

Launch the XODK application alongside your dashboard. Under **Settings → Services → Control**, set a web server password and enable **Allow remote control via HTTP**. The default username is `kodi` and the default port is `8080`.

Scan the QR code on the Control page or open `http://<xbox-ip>:<port>/` from the same LAN. The web Home reads the active skin’s Home menu, including its labels, order and visibility settings. With the default configuration it opens **Play → Recently played**. Tap a cover to launch that game on the Xbox. **All games** and **Get games** use the Xbox library. Any setup or version choices appear on the TV and can be operated with **Remote**. External games take over the console until you return to Kodi.

**Watch** shows the Xbox movie library and opens a selected movie in Chorus2. The original Chorus2 movie link `/#movies` still works. **Photos** browses configured picture sources, and **Favourites** opens saved favourites on the TV. Optional Home sections offer their configured Xbox action. In Chorus2, **Remote** also supports playback and the Xbox search keyboard.

Chorus2 receives playback and keyboard notifications over a WebSocket on the same port. Pausing or resuming with the Xbox controller updates the browser's Now Playing controls. Disabling **Allow remote control via HTTP** closes the connection. After enabling it again, reload Chorus2 to reconnect. [Physical test results](OMEGA-PARITY.md#chorus2-movie-control)

### Tailscale phone setup

In an XODK build with Tailscale support, open **Settings → Services → Remote access → Set up Tailscale**. Accept the web-server prompt if shown. Scan the approval code with the phone camera, sign in to Tailscale and approve **kodi-xbox**. Connect the [Tailscale app](https://tailscale.com/download) on the phone using that account. The TV then shows a new QR code and the HTTP address for Chorus2. Scan it while Kodi is running.

If Safari asks for a login, use the Kodi web-server credentials under **Services → Control**. **Access Chorus2 over Tailscale** disconnects or reconnects the Xbox using its saved identity. [Physical test results](OMEGA-PARITY.md#chorus2-over-tailscale)

### LAN MCP dashboard status

In **Settings → Services → Control**, enable HTTP, then **Allow LAN MCP dashboard access**. Choose **Show LAN MCP address** to see the endpoint. Configure a Streamable HTTP client with that numeric LAN URL (for example, `http://192.168.1.20:8080/mcp`) and the same HTTP Basic credentials as Chorus2. The Xbox accepts MCP revision `2025-11-25`. Call `tools/list` to discover `games`, `dashboard` and `screenshot`. Call `screenshot` with empty arguments to receive the current Kodi screen as an inline JPEG. HD captures retain the framebuffer resolution. SD captures use square pixels at the display’s 4:3 or 16:9 aspect. Call `dashboard` with `{"action":"status"}` (older clients can still call `dashboard_status` with empty arguments). It returns the active Kodi window ID and name, application version, volume, mute state and active players. `kodi_uptime_seconds` measures this Kodi run and `xbox_uptime_seconds` measures time since the Xbox kernel started. Under `memory`, `total_bytes` and `available_bytes` report physical RAM. Under `ftp`, `listening` reports whether the server accepts connections, `connections` counts open control sessions (including idle and pre-login clients), and `uploads` and `downloads` count active file transfers. Directory listings are excluded. Switching off MCP leaves Chorus2 available. [Questions tested on hardware](MCP-QUESTIONS.md)

Call `games` with `{"action":"search","filters":{"genre":["Action","Racing"]}}`. Use `filters` to list fields and `filter_values` with a field name and current filters to predict the count after toggling each value. Pass `null` as a choice to match missing metadata. Search and filter values accept `offset` and `limit` (1–50). Use `details` with a returned `game_id` for metadata and version paths. Use `show_results` with the same filters to display the wall, then `focus` with an ID from those results. IDs are the collection items' full paths and stay valid while those paths stay the same.

Search and details return `last_played` (Xbox local date and time, or `null` when unknown) and `play_count` (recorded launches). Grouped titles combine the counts for their distinct installed paths and use the latest launch date. Pass `"sort":"play_count"` or `"sort":"last_played"` to search for the most played or most recently played games first. Filters apply before sorting and pagination.

The XODK build reuses Kodi's HTTP listener, JSON parser and main-thread handlers. XbFoundry's [Xbox MCP sample](https://github.com/XbFoundry/xbdk/tree/ff78958951abb7f3b6a5a1fa288f2c66c892fc71/samples/mcp) supplied the request nesting guard. Its [cxxmcp recipe](https://github.com/XbFoundry/xbdk/blob/ff78958951abb7f3b6a5a1fa288f2c66c892fc71/pkgbuilds/cxxmcp/PKGBUILD) builds the tool registry and protocol library for the XBDK toolchain with server-only dependencies.

### Voice search from the phone dashboard

On the dashboard web page, open **Play → Voice search**. On iPhone, tap the keyboard microphone, say “Show Spider-Man games,” then tap **Show games**. You can also type the request. Browsers with an available local speech recognizer can submit the transcript directly. Keyboard dictation uses the phone's configured keyboard and language settings.

The browser loads a quantized FLAN-T5-small model from the Xbox on the first voice request (about 100 MB). It extracts a title on the phone and calls the LAN MCP `games` tool with `show_results`. The phone displays the games returned by the Xbox while the TV opens the filtered Games wall. **Use game title** searches directly. Enable **Allow LAN MCP dashboard access** under **Settings → Services → Control** for both search modes.

### Remote MCP directly from the Xbox

On an XSSH-enabled build, choose **Settings → Services → Remote access → Pair a phone**. Scan the QR code on your home Wi-Fi and follow the steps to register the Xbox with ngrok. The console opens the tunnel and accepts bearer-authenticated requests at `/mcp`. [Build and pairing instructions](tools/xssh-xodk/README.md)

### Try remote MCP through ngrok from a LAN computer

Enable LAN MCP on the Xbox. On a computer that can reach it, install the ngrok Python SDK (`python -m pip install ngrok`) and run the relay from the repository root:

```sh
python xbox/tools/ngrok-mcp.py --xbox 192.168.1.20 --url https://YOUR-ASSIGNED-DOMAIN.ngrok-free.dev
```

Enter the ngrok authtoken, the Xbox HTTP password, and a separate random agent bearer token of at least 32 ASCII characters at the hidden prompts. The relay also accepts `NGROK_AUTHTOKEN`, `KODI_PASSWORD`, and `XBOX_MCP_BEARER`. Use `--port` or `--username` for nondefault Xbox HTTP settings. When ngrok finishes connecting, the relay prints the public URL ending in `/mcp`. Configure a Streamable HTTP client with that URL and `Authorization: Bearer <agent token>`. The relay runs on the LAN computer for the duration of the trial. Ctrl+C stops it.

### FTP and Games

The XODK build provides an FTP server on TCP port 21. Under **Settings → Services → FTP server**,
enable the service to accept connections. The default username is `xbox` and the default password is `xbox`, both lowercase. You can change either in the same settings screen. Fresh profiles start with FTP disabled.
Choose **Connection details** on the FTP settings screen to see the Xbox's LAN address, port and username. The root lists accessible partitions by letter, the running application under `/Q`, and a readable optical disc under `/D`. Both active and passive clients can transfer and resume files. Plain FTP
sends credentials and file contents in clear text, so use it on a trusted LAN.
Before uploading a large movie, a client can issue `AVBL /F` to read the free bytes on F.
When resuming an interrupted upload, use `SIZE` to find the remote file length.

From Home, choose **Play → All games** for the mixed library, or choose a platform logo to browse that system. Selecting a title with multiple installed versions opens a launcher chooser. See [Games library and artwork setup](GAMES-ARTWORK.md) to index emulator installations.

**Snowboard Kids 2 (USA)** shows **Xbox port available** on its existing Nintendo 64 entry when Play recognizes a local, big-endian USA `.z64`. Press **A** to play with the emulator or **X** to **Set up port**. Setup reuses the indexed ROM. Choose your locally built `game.xbe` or use **How to build it** for the guide. You can also put the build in `E:\KodiPorts\SK2\game.xbe` to skip the picker. Confirm the launcher download and select **Start game**. Press Start in the launcher for the race mod selector. After that, **A** launches the version you last played and **X** opens **Change version**. [Private build instructions](https://github.com/ZacharyLeahan/snowboardkids2-recomp-nxdk/blob/xbox-launcher-v0.1.0/xbox/README.md#rom-free-launcher-and-local-gameplay-build) · [Original Xbox test results](tools/native-ports/RESULTS.md)

Open **Play → Get games**, beside **All games**, to see games available to install. Choose **Super Mario War** or **Neverball** and select **Install and play**. Neverball requires a 128 MB Xbox. Both games include their own data. Kodi verifies the package and opens the game. Installed games appear in All games and, after launch, Recently played.

Choose **Check for game updates** in the wall’s Options menu. Kodi checks the [release catalog](xodk/application/nativeports/releases.json) and can show just the games with updates. An installed standalone game with an **Update available** badge has two actions: **A** plays the installed version and **X** opens the update. **Release notes** in the download dialog shows the GitHub notes for that exact tag. Browsing and reading those notes use the bundled or last checked catalog.

To map a new Neverball release, download its complete Xbox ZIP and run `python xbox/tools/native-ports/prepare_neverball.py TAG PATH_TO_ZIP` in the Omega checkout with the GitHub CLI installed. This checks the published asset digest, verifies the package layout, and copies the tagged release notes into the catalog. Review and publish the changed `releases.json` to make the update available to Xboxes on their next check.

For native Xbox titles, Omega looks in the Games folders on E, F and G until you configure a Programs source named
**Games**. To choose a folder with the controller, open the Games wall's left menu and select
**Manage Sources → Add source → Browse**. Select the folder, name the source **Games** and
confirm. Kodi also recognizes the numbered names it assigns when you add another Games folder.
Each installed title needs a `default.xbe` in its own subfolder.
For Redux titles, publisher, release year and existing play history, copy the Redux profile's
`Database/MyPrograms1.db` into the Omega profile's `userdata/Database` directory while
the dashboards are idle. Omega reads this catalog and records new launches in its own
`XboxGameHistory.db`. Covers are loaded from installed game folders. Select a game and
open Information to read its overview. The home panel orders recently played titles first.

From the Games wall, press **Left → Filter**. Combine fields such as genre, publisher, developer, year, platform and launch method. Selecting two genres includes either genre. Adding a publisher narrows those results to that publisher. The value counts reflect the other active filters.
Choose **Jump to letter** to move to the first visible game with that initial.
The picker includes only initials in the current list. Choose **#** for
titles beginning with a number, symbol, or letter outside A–Z.
**Update library** scans each installed game's `default.nfo`, `program.nfo`, or
`_resources/default.xml` and saves local metadata in `XboxGameMetadata.db`.
After scanning, these filters also work on a fresh Omega profile with local game metadata.
For installations without a title in their metadata, the scan reads the embedded XBE title.
Information shows the cover, year, publisher, genres and overview when those are available.
Omega can use JPEG or PNG `poster_small`, `poster`, and `fanart` files in
`_resources/artwork`. The wall prefers the full poster on memory-upgraded
consoles and the small poster on 64 MiB systems. Media info shows the full
poster alongside the selected game's details when both sizes are available.
For games without covers, a library update checks the installed title's saved icon
and the image embedded in `default.xbe`. These square icons appear above the game name.
Choose **Media info** under Viewtype to read the selected game's overview as you browse.
Choose the play-count sort to order titles by their imported and subsequent Omega launches.
**Last played** in the left menu opens the same 25-title selection shown on Home.
When a title supplies features, **Game features** groups games by their metadata labels,
such as Local multiplayer or System Link. Omega reads both Redux feature columns and
repeated `generalfeature` and `onlinefeature` elements in local game metadata.

Use the context menu on an installed game to add it to **Favourites**. Omega can launch
these shortcuts, Redux `RunXBE` shortcuts and `PlayDisc()` entries for a mounted game disc.
Choose **Saved games** in the same menu to browse the selected game's hard-disk save
slots. Select a slot to see its timestamp and folder under `E:\UDATA`.
Slots show their saved image when present and fall back to the title's icon.
The Games wall's left menu also has **Saved games**. It lists titles from
`E:\UDATA`, including saves left behind after uninstalling a game. Select a slot and choose
**File manager** to open the save's folder in the left pane for copying.
An existing Omega profile keeps its chosen debug-overlay setting. A fresh profile
starts with the overlay hidden.

For native widescreen Estuary menus, configure the Xbox build with `-DKODI_XBOX_HD_MENUS=ON`.
Kodi prefers 1280×720 when the console advertises that mode and otherwise uses its usual SD selection.
The option defaults to off. On a 128 MiB Xbox, a 720p build played two local AVI clips in A → B → A order and returned to Home after each Stop. The Home logo uses a transparent 192 × 53 PNG filtered from Kodi’s original artwork for the 192 × 56 Estuary control. Fonts and sidebar icons use the original Estuary assets.

For a custom dashboard, pass `'-DKODI_XBOX_DASHBOARD_PATH=E:\Dashboard\default.xbe'`
to the XODK build script, substituting the installed dashboard path. Exit uses
the system dashboard on builds that leave this option empty.

File Manager shows the mounted hard disk drives on a profile with no file sources.
Configured file sources keep their names and locks. A readable Xbox data disc appears as
**DVD drive**. The application files remain accessible under **Home folder**.
Select `default.xbe` in the root of a game disc to boot it. File Manager can
also launch executables on a hard disk or copy files from a readable disc.
The Emulators shortcut honors a configured Programs source named **Emulators**.
Without that source it looks for Emulators folders on E, F and G.

### Movie controls and subtitles

While a movie is playing, **White** opens movie information and **Black** opens
player process information. Use the playback menu's **Subtitle settings** to
switch tracks, adjust timing or open a local SubRip file. A `.srt` alongside a
movie with the same base name is discovered automatically. A language suffix,
such as `Movie.en.srt`, identifies the track in the chooser. Omega remembers the
selected track and subtitle settings for the library file.

The XODK MPEG-2 player accepts progressive 4:2:0 MPEG-2 video with stereo MP2 audio in an
MPEG program stream. It sizes its picture queue for the memory available when playback starts.

### Xbox drive information

Settings → System information → Storage reads the disk identity and ATA security state and shows free and total space on mounted data partitions. Summary shows free space on the volumes containing the current profile’s Games folders. Opening the screen performs read-only queries. Password protection can be enabled while the drive is unlocked for this boot.

The presentation was informed by [Darkone83’s XbDiag](https://github.com/Darkone83/XbDiag). The original Xbox IDE pass-through layout was checked against [Team Assembly’s XKHDD in Antonic901’s XBMC4Xbox Redux](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/xbmc/platform/xbox/XKHDD.cpp). The Xbox port supplies the Omega UI integration and ATA decoding.

### Xbox video and cooling information

In Settings → System information, Video shows the GUI dimensions. On XODK it also shows the selected Xbox output timing and detected AV pack. The encoder row identifies the responding chip over SMBus. Hardware samples cooling every two seconds while the page is visible. The XODK board sensor measures temperature near the GPU. Fan duty is the controller’s percentage readback. The sample time advances even when the temperature holds steady.

The read-only encoder and fan queries follow the hardware conventions in [XBMC4Xbox Redux’s encoder detection](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/xbmc/utils/SystemInfo.cpp) and [fan controller](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/xbmc/platform/xbox/utils/FanController.cpp). Output timing and board temperature use the pinned [XODK video](https://github.com/kooscode/xodk/blob/v0.1.11/src/graphics/video/video_modes.cpp) and [sensor](https://github.com/kooscode/xodk/blob/v0.1.11/src/console/system/temperatures.cpp) implementations. [Licenses and attribution](LICENSE-CREDITS.md)

### Console identity and dashboard diagnostics

Hardware shows the console serial returned by the kernel, the production week, factory and line encoded in a valid retail serial, and an encoder-based motherboard family estimate. The exact assembly date is printed on the chassis label. A replacement board or edited EEPROM can disagree with that label. GPU and MCP revision values come from the running kernel. [XboxDevWiki serial number layout](https://xboxdevwiki.net/Xbox_Manufacturing_Process#Serial_Number)

Video distinguishes the onboard analog encoder and the console’s AV mode from an installed digital HDMI board. To identify an installation from your own records, set the optional attributes in your profile’s `console-hardware.xml`. For example:

```xml
<hardware modchip="MakeMHz Project Stellar" hdmi="MakeMHz Stellar XboxHD+" />
```

The two names appear with an **owner profile** label. The HDMI firmware row reads the three version registers used by the MakeMHz utility. An all-zero reply is ambiguous on newer hardware. The Xbox kernel build in Summary identifies the running Xbox kernel. StellarOS and HDMI-board firmware are separate versions.

Summary adds the console game region, dashboard language and configured speaker/digital audio modes. Network reports negotiated Ethernet speed and duplex. Video shows the console TV standard alongside the current scanout. Storage reports drive type or nominal RPM where available, active Ultra DMA mode, SMART capability or enablement, and allocation-unit size on each mounted data volume. SMART enablement alone conveys no drive-health result. [Dashboard source audit and licenses](LICENSE-CREDITS.md#system-information-source-audit)
