# Games wall cover and preview timing

On a 128 MiB original Xbox browsing a mixed-platform library, the median time from releasing the right trigger to seeing the surrounding covers settle fell from **1,131 ms to 732 ms**. The candidate finished sooner on 13 of 14 paired holds. Every page still took longer than 250 ms.

## Physical controller and HDMI

Both builds came from the same canonical Omega checkout. The baseline used [the default-branch revision under test](https://github.com/ZacharyLeahan/xbmc-nxdk/commit/81b9e8ea7d42929c11f05933084e18a33b6858c9). Both used XODK v0.1.11, the same profile, a five-column wall and SD Estuary. Each timing XBE had the same test-only hooks for positioning the controller and logging selection changes. Ordinary navigation and decoding ran through the Games window.

| Across 14 full-pressure holds per build | Baseline | Candidate |
| --- | ---: | ---: |
| Median release to settled covers | 1,131 ms | 732 ms |
| Fastest to slowest landing | 708–1,446 ms | 474–1,257 ms |
| Median release to settled item counter | 98 ms | 120 ms |
| Index changes from the last held poll to the first released poll | 0/14 | 0/14 |
| Landings with a complete surrounding page already visible at release | 0/14 | 0/14 |

Each pair started at the same index with the same KVM controller pressure and duration. Six holds lasted 900–1,900 ms and eight lasted 510–740 ms. Faster or slower processing can change how far the controller travels before release. The [individual measurements](landings.csv) include both landing indices.

The Cam Link supplied HDMI video. The analysis aligned the KVM release timestamp to the capture clock and sampled 30 frames per second. For each of 19 surrounding covers it compared a center patch with the settled page. The selected tile can animate, so its pixels were excluded. Results have approximately one captured frame (33 ms) of time resolution. A separate fixed-index route compared the same artwork on both builds. On the baseline, a 20-cell wall could decode 29–30 images during a landing. The candidate ordinarily loaded 19–20 on a full page.

Thirteen paired starting pages had matching row geometry. On those pages the largest mean absolute RGB difference for any sampled unselected cover patch was 3.44 on a 0–255 scale in the encoded HDMI footage. One starting index was approached from opposite directions, putting it on different rows. It was excluded from the pixel comparison.

## Preview behavior

A physical pass requires moving footage inside the selected tile. A file opening or a decoder log alone is insufficient.

| Controller check | Observed result |
| --- | --- |
| Two previously late selections, one native and one N64 | Both showed motion on all six targeted retests with a longer dwell and all ten alternating short-dwell retests. On the short-dwell route the first draw came 1.34–1.87 s after the release poll, including the configured 1.2 s focus delay. |
| Intermittent miss | An earlier candidate run kept the N64 cover on screen during one right-trigger landing. The first attempt to open its indexed clip came 5.74 s after release, immediately before focus changed. Its next left-trigger landing played. The delayed attempt remains unexplained. |
| Missing clip followed by a working clip | The missing entry retained a static cover. The next arcade selection showed moving footage. |
| Tap and pressure | RT and LT taps moved five entries (one row). From the same index, 1,150 ms at pressure 76/255 moved 40 entries and at 255/255 moved 470. |
| HD menus | Cam Link reported 1280 × 720 at 60 Hz for the separate HD-menu build. The saved recording shows a moving preview. The capture device disconnected partway through this run. The timing table uses complete SD recordings. |

## Stock-memory xemu

Two isolated 64 MiB guests used the canonical candidate with the [preview-memory route](../preview-memory/README.md). Each visited two selections and returned Home for 30 cycles. The cover-only fixture produced **60/60 static pairs**. The preview fixture produced **60/60 moving pairs**. The audit compares framebuffer crops for movement and checks the expected clip color. The observed floor across all warm checkpoints was 7,532 KiB free in the cover arm and 6,748 KiB in the preview arm. Every sampled return Home in both arms reported 8,249,856 bytes of texture storage. These are sampled guest readings. Stock 64 MiB physical Xbox performance remains unverified.

## Changes and remaining work

- [Visible rows](../../port/xbmc/guilib/GUIBaseContainer.cpp) restrict synchronous cover work on the Games wall to the current page on upgraded consoles as well as stock machines.
- [Local texture reads and edge padding](../../port/xbmc/guilib/Texture.cpp) read known-size installed artwork directly and extend each row using its own final texel. [JPEG decoding](../../port/xbmc/guilib/JpegIO.cpp) can write BGRA scanlines directly. [XODK texture upload](../../port/xbmc/guilib/TextureGL.cpp) accepts that byte order. The wall keeps its existing decode dimensions.
- [Preview selection](../../port/xbmc/programs/GamePreview.cpp) tries indexed media from grouped versions before guessing filenames, preserves saved choices, and defers the shared native-video lookup until the earlier candidates fail.
- A separate per-file disk cache prototype added first-visit writes, validation and seeks. Several cold pages took longer. The candidate reads installed artwork directly.

A read-only packed-cache experiment isolated the cost of reading prepared thumbnails. On five preloaded pages, ten light-trigger landings took 212–686 ms (median 431 ms). Only one met 250 ms. Those pages and trigger pressures differ from the paired test above. A production cache would also need reliable invalidation when artwork changes.

## Build fingerprints

| SD XBE | SHA-256 |
| --- | --- |
| Baseline with controller timing hooks | `28027ce67e411f51707b45a752680a431b42b9ecf4f0acc0ba6178fda397b541` |
| Candidate with the same hooks | `a0052a3575a7bc75ae7c7e664471f1a6f8e140433eb312bd3b87a5a538cc956b` |
| Candidate release without test hooks | `30445872076a2aa0f52238939a9d3a362db6f8f068c03889b636bdbe151a0e8f` |

## Controller scheduling experiments

Two follow-up test builds ran the same 14 holds on the physical Xbox. Giving one background artwork worker normal thread priority moved the median to 716 ms, less than one capture frame away from 732 ms. Waiting 96 ms before scheduling a cover that appeared during a hold produced a 620 ms median (426–790 ms). That build still missed the full-page target on every hold, and the item counter took 545 ms to settle on one landing. The deferral could also postpone useful covers during slow scrolling. It remains a candidate for a light-pressure scrolling comparison and stock-memory validation. Neither experimental scheduling change is in the release.
