#ifndef PLAYTIME_ICONS_H
#define PLAYTIME_ICONS_H

/* Serves a JPEG thumbnail of the game icon at icon_path (title_id names the
 * game for the on-disk cache). size is the longest edge in pixels.
 * Returns 0 when a response was sent, -1 when nothing was sent. */
int icons_serve_jpeg(int client_fd, const char *title_id, const char *icon_path,
                     int size);

#endif
