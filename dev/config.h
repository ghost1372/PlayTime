#ifndef PLAYTIME_CONFIG_H
#define PLAYTIME_CONFIG_H

/*
 * Central place for every project-specific string and constant.
 * Change them here; nothing else in the code base hard-codes them.
 * Values wrapped in #ifndef can also be overridden from the Makefile (-D...).
 */

/* Version is normally injected by the Makefile (-DPAYLOAD_VERSION). */
#ifndef PAYLOAD_VERSION
#define PAYLOAD_VERSION "dev"
#endif

/* Branding shown in the web UI (sent to the page by GET /api/info; do not use
 * " or \ in these strings) */
#define PLAYTIME_APP_NAME       "PlayTime"
#define PLAYTIME_TAGLINE        "View and edit your play time"
#define PLAYTIME_AUTHOR         "Mahdi Hosseini"
#define PLAYTIME_REPO_URL       "https://github.com/ghost1372/PlayTime"

/* Name shown in the PS5 running-process list (thread name, max 19 chars). */
#ifndef PAYLOAD_PROCESS_NAME
#define PAYLOAD_PROCESS_NAME   "PlayTime.elf"
#endif

/* Web server */
#ifndef PLAYTIME_PORT
#define PLAYTIME_PORT 7788
#endif

/* 1: open the PS5 browser at http://127.0.0.1:<port> when the payload starts.
 * 0: do not; use this when a host app opens the page itself (its own browser
 * dialog), so the payload does not replace that app with the system browser.
 * The Makefile sets this from LAUNCH_BROWSER (default 1). */
#ifndef PLAYTIME_LAUNCH_BROWSER
#define PLAYTIME_LAUNCH_BROWSER 1
#endif

/* Icon thumbnails: the console's 512x512 PNG icons are made into small JPEGs
 * once (see icons.c) and cached here. PLAYTIME_ICON_SIZE is the card size,
 * PLAYTIME_THUMB_SIZE the small size used in list rows. */
#ifndef PLAYTIME_ICON_SIZE
#define PLAYTIME_ICON_SIZE 384
#endif
#ifndef PLAYTIME_THUMB_SIZE
#define PLAYTIME_THUMB_SIZE 160
#endif
#ifndef PLAYTIME_THUMB_DIR
#define PLAYTIME_THUMB_DIR "/data/playtime-thumbs"
#endif

/* Anti-CSRF header the UI sends on edits ("<name>: 1"); requests without it
 * are rejected. Matched case-insensitively. The page reads the name from
 * /api/info, so changing it here is enough. */
#define PLAYTIME_CSRF_HEADER    "X-PlayTime"

/* Console database */
#ifndef APP_DB_PATH
#define APP_DB_PATH "/system_data/priv/mms/app.db"
#endif

/* Where app.db is copied once before the first edit. */
#ifndef GAMES_BACKUP_PATH
#define GAMES_BACKUP_PATH "/data/playtime_app.db.bak"
#endif

/* Upper bound accepted for an edited value (units; ~12 years of seconds). */
#define PLAYTIME_MAX_VALUE 400000000LL

/* Seconds represented by one unit of playedTimeOnConsole. If the numbers on the
 * dashboard turn out to be off by a constant factor, this is the one place to
 * fix it (1 = the column counts seconds, which matches what the console shows).
 * It is sent to the UI as unitSeconds. */
#ifndef PLAYTIME_UNIT_SECONDS
#define PLAYTIME_UNIT_SECONDS 1
#endif

/* Maximum number of console users listed (one tbl_iconinfo_<userId> each). */
#define PLAYTIME_MAX_USERS 8

/* Titles that are NOT listed: 9-character title IDs, comma separated.
 * PPSA77890 is the PlayTime app itself (a Media app, not a game). */
#define PLAYTIME_EXCLUDED_TITLES \
    "PPSA01650", /* YouTube */    \
    "PPSA01651", /* YouTube */    \
    "PPSA01652", /* YouTube */    \
    "PPSA77890"  /* PlayTime app */

#endif
