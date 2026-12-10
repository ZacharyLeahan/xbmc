# Questions to ask the Xbox

Physical Xbox, authenticated public MCP endpoint. The existing build answered 30 of 42 questions. The updated build answered 34. Both runs discovered the same two tools, `dashboard` and `games`.

Each question was mapped to MCP calls and checked against the returned fields or library results. Questions that share a status field used the same snapshot. For the five action requests at the end, the check inspected advertised actions. This measures what an agent can answer with MCP. Natural-language routing in individual agent apps needs a separate test.

## What belongs in the tools

- **Dashboard status.** Add the active window name and total and available physical RAM. Clients can calculate used RAM. The retest checked the installed memory against the hardware configuration and verified the available reading was within its bounds.
- **Games.** Search, filter refinement, details and history already cover the read-only questions. Put launch under `games.launch` so the same game ID can carry through from search. It needs its own launch-and-return test.
- **Screenshots.** The follow-up hardware test called the new `screenshot` tool with empty arguments over LAN and authenticated ngrok. Both returned a 720×480 JPEG of the current Kodi screen in an MCP image content block.
- **Media.** Movie search, now playing and playback control would share one `media` tool. Test it with a known movie playing so its title, pause state and resume can be checked independently.
- **Temperature and disk capacity.** Consider more read-only dashboard fields after validating the temperature sensor and per-drive free space. Neither needs a separate tool.
- **Restart.** If exposed, make it an explicit dashboard action. Its integration test should verify that the Xbox restarts and the client reconnects.

## Question-by-question results

| Question | MCP route | First run | Retest |
| --- | --- | --- |
| How long has Kodi been running? | dashboard.status | Answered | Answered |
| How long since the Xbox kernel started? | dashboard.status | Answered | Answered |
| Which Kodi version is running? | dashboard.status | Answered | Answered |
| What is the volume level? | dashboard.status | Answered | Answered |
| Is the sound muted? | dashboard.status | Answered | Answered |
| Is an audio or video player active? | dashboard.status | Answered | Answered |
| What is the active window ID? | dashboard.status | Answered | Answered |
| Can FTP accept connections? | dashboard.status | Answered | Answered |
| How many FTP clients are connected? | dashboard.status | Answered | Answered |
| Are any uploads in progress? | dashboard.status | Answered | Answered |
| Are any downloads in progress? | dashboard.status | Answered | Answered |
| What is the active screen called? | dashboard.status | Gap | Answered |
| How much physical RAM does the console have? | dashboard.status | Gap | Answered |
| How much physical RAM is available now? | dashboard.status | Gap | Answered |
| What is the CPU temperature? | dashboard.status | Gap | Gap |
| How much free disk space is left on F? | dashboard.status | Gap | Gap |
| What is the current movie title? | dashboard.status | Gap | Gap |
| How much physical RAM is currently in use? | dashboard.status (calculated) | Gap | Answered |
| Is FTP connected but idle? | dashboard.status (calculated) | Answered | Answered |
| Which game attributes can I filter on? | games.filters | Answered | Answered |
| Which genres can I browse? | games.filter_values | Answered | Answered |
| Which platforms can I browse? | games.filter_values | Answered | Answered |
| Which publishers can I browse? | games.filter_values | Answered | Answered |
| Which developers can I browse? | games.filter_values | Answered | Answered |
| Which release years can I browse? | games.filter_values | Answered | Answered |
| Which game features can I browse? | games.filter_values | Answered | Answered |
| Which installation types can I browse? | games.filter_values | Answered | Answered |
| Do I have games from a particular publisher? | games.search | Answered | Answered |
| Does the predicted publisher count match the search? | games.filter_values + search | Answered | Answered |
| Which versions of this game are installed? | games.details | Answered | Answered |
| How many recorded launches does this game have? | games.details | Answered | Answered |
| When was it last played, if recorded? | games.details | Answered | Answered |
| What metadata is available for this game? | games.details | Answered | Answered |
| Which games have I launched most often? | games.search | Answered | Answered |
| Which games did I play most recently? | games.search | Answered | Answered |
| Can I find games with missing publisher information? | games.search | Answered | Answered |
| Can I narrow a publisher search by genre? | games.filter_values + search | Answered | Answered |
| Can you show me a screenshot? | `screenshot` | Gap | Verified in follow-up |
| Can you launch the selected game? | MCP discovery only | Gap | Gap |
| Which movies match this title? | MCP discovery only | Gap | Gap |
| Can you pause playback? | MCP discovery only | Gap | Gap |
| Can you restart the console? | MCP discovery only | Gap | Gap |
