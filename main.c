/* SPDX-License-Identifier: GPL-3.0-only */

/* Playlist Shortcuts: Settings > Choose Playlists lists the iPod's playlists;
 * the ones ticked there appear on the Main Menu under Playlists and open
 * their song list as the stock Playlists menu does.
 *
 * The Main Menu has SLOTS fixed rows. Each slot keeps a playlist's persistent
 * id, its name for the row's label, and a bool that shows the row, which
 * Settings > Main Menu also flips. */

#include "library.h"
#include "osos-2.0.5.h"
#include "rv_api.h"
#include "rv_libc.h"
#include "rv_menus.h"
#include "rv_ui.h"
#include <stddef.h>

#define SLOTS 8
#define MAX_PLAYLISTS 300

#define KEY_SHOWN(slot) (1 + (slot)) /* bools 1..8, declared */
#define KEY_IDS 20                   /* blob: SLOTS persistent ids */
#define KEY_NAME(slot) (30 + (slot)) /* strings 30..37 */

static rv_extension_handle self;

static uint64_t slot_id[SLOTS];
static char slot_name[SLOTS][NAME_BYTES];

/* The picker's snapshot of the library, while it is open. */
static struct playlist *playlists;
static uint32_t playlist_count;
static int dirty; /* a slot changed since the settings were last flushed */

static int chosen(int slot)
{
    return slot_id[slot] && rv_setting_get_int(self, KEY_SHOWN(slot));
}

static int slot_of(uint64_t id)
{
    for (int slot = 0; slot < SLOTS; slot++)
        if (chosen(slot) && slot_id[slot] == id)
            return slot;
    return -1;
}

static int chosen_count(void)
{
    int n = 0;
    for (int slot = 0; slot < SLOTS; slot++)
        n += chosen(slot);
    return n;
}

static void store_name(int slot, const char *name)
{
    size_t length = strlen(name);
    if (length >= NAME_BYTES)
        length = NAME_BYTES - 1;
    memcpy(slot_name[slot], name, length);
    slot_name[slot][length] = 0;
    rv_setting_write(self, KEY_NAME(slot), RV_SETTING_TYPE_STRING, slot_name[slot],
                     (uint32_t)length);
}

static void store_slot(int slot, uint64_t id, const char *name)
{
    slot_id[slot] = id;
    rv_setting_write(self, KEY_IDS, RV_SETTING_TYPE_BLOB, slot_id, sizeof slot_id);
    store_name(slot, name);
    rv_setting_set_int(self, KEY_SHOWN(slot), id != 0);
    dirty = 1;
}

static void load(void)
{
    memset(slot_id, 0, sizeof slot_id);
    rv_setting_read(self, KEY_IDS, slot_id, sizeof slot_id);
    for (int slot = 0; slot < SLOTS; slot++) {
        uint32_t n = rv_setting_read(self, KEY_NAME(slot), slot_name[slot], NAME_BYTES - 1);
        slot_name[slot][n] = 0;
    }
}

static void setting_changed(uint16_t key)
{
    if (key == RV_SETTING_KEY_ALL)
        load();
}

/* Picker */

static void release_snapshot(void)
{
    if (playlists)
        rv_free(self, playlists);
    playlists = NULL;
    playlist_count = 0;
}

static uint32_t picker_count(const struct rv_context *ctx)
{
    (void)ctx;
    return playlist_count;
}

static const char *picker_row(const struct rv_context *ctx, uint32_t index,
                              const char **detail)
{
    (void)ctx;
    *detail = NULL;
    if (index >= playlist_count)
        return "";
    if (slot_of(playlists[index].id) >= 0)
        *detail = "On";
    return playlists[index].name;
}

/* Select ticks or unticks a playlist; a ninth stays unticked. */
static int picker_select(const struct rv_context *ctx, uint32_t index)
{
    (void)ctx;
    if (index >= playlist_count)
        return 0;
    const struct playlist *entry = &playlists[index];
    int slot = slot_of(entry->id);
    if (slot >= 0) {
        store_slot(slot, 0, "");
    } else {
        for (slot = 0; slot < SLOTS && chosen(slot); slot++)
            ;
        if (slot == SLOTS)
            return 0;
        store_slot(slot, entry->id, entry->name);
    }
    rv_ui_refresh(self, "picker");
    return 0;
}

static void picker_closed(const struct rv_context *ctx)
{
    (void)ctx;
    release_snapshot();
    /* Settings reach the disk only before sleep; a hard reset would lose them. */
    if (dirty)
        rv_setting_flush();
    dirty = 0;
}

/* Reads the library before the screen opens, so its rows are ready, and
 * renames the chosen rows whose playlist was renamed in iTunes. */
static void open_picker(const struct rv_context *ctx)
{
    (void)ctx;
    release_snapshot();
    playlists = rv_alloc(self, MAX_PLAYLISTS * sizeof *playlists);
    if (playlists)
        playlist_count = library_read(playlists, MAX_PLAYLISTS);
    for (uint32_t i = 0; i < playlist_count; i++) {
        int slot = slot_of(playlists[i].id);
        if (slot >= 0 && strcmp(slot_name[slot], playlists[i].name))
            store_name(slot, playlists[i].name);
    }
    rv_ui_push(self, "picker", NULL);
}

static char caption[24];

static const char *picker_caption(const struct rv_context *ctx)
{
    (void)ctx;
    int n = chosen_count();
    if (!n)
        return "None Chosen";
    rv_format(caption, sizeof caption, "%d on Main Menu", n);
    return caption;
}

/* Main Menu rows */

/* Opens the slot's playlist; one that is gone, or an empty slot that
 * Settings > Main Menu turned on, opens the picker instead. */
static void open_slot(const struct rv_context *ctx, int slot)
{
    if (slot_id[slot] && library_open(slot_id[slot], slot_name[slot], ctx->controller))
        return;
    open_picker(ctx);
}

static const char *slot_label(int slot)
{
    return slot_name[slot][0] ? slot_name[slot] : "Choose Playlists";
}

#define SLOT_FUNCTIONS(n)                                                              \
    static void open_##n(const struct rv_context *ctx) { open_slot(ctx, n); }          \
    static const char *label_##n(const struct rv_context *ctx)                         \
    {                                                                                  \
        (void)ctx;                                                                     \
        return slot_label(n);                                                          \
    }
SLOT_FUNCTIONS(0)
SLOT_FUNCTIONS(1)
SLOT_FUNCTIONS(2)
SLOT_FUNCTIONS(3)
SLOT_FUNCTIONS(4)
SLOT_FUNCTIONS(5)
SLOT_FUNCTIONS(6)
SLOT_FUNCTIONS(7)

#define SLOT_ENTRY(n, label)                                                           \
    RV_MENU_ENTRY(RV_MENU_MAIN, RV_MAIN_PLAYLISTS,                                     \
                  RV_ROW_ACTION(label, open_##n, .text = label_##n),                   \
                  .shown_by = KEY_SHOWN(n), .preview = RV_PREVIEW_MUSIC)

static const struct rv_menu_entry entries[] = {
    RV_MENU_ENTRY(RV_MENU_SETTINGS, RV_SETTINGS_MAIN_MENU,
                  RV_ROW_ACTION("Choose Playlists", open_picker),
                  .pane = RV_PANE(.caption_text = picker_caption,
                                  .bitmap = RV_BITMAP("settings-playlist-shortcuts"))),
    SLOT_ENTRY(0, "Playlist 1"), SLOT_ENTRY(1, "Playlist 2"), SLOT_ENTRY(2, "Playlist 3"),
    SLOT_ENTRY(3, "Playlist 4"), SLOT_ENTRY(4, "Playlist 5"), SLOT_ENTRY(5, "Playlist 6"),
    SLOT_ENTRY(6, "Playlist 7"), SLOT_ENTRY(7, "Playlist 8"),
};

static const struct rv_screen screens[] = {
    RV_SCREEN_DYNAMIC_LIST("picker", "Choose Playlists", picker_count, picker_row,
                           .dynamic.select = picker_select,
                           .dynamic.empty = "No Playlists", .closed = picker_closed,
                           .bitmap = RV_BITMAP("settings-playlist-shortcuts")),
};

static const struct rv_setting settings[] = {
    RV_SETTING_BOOL(KEY_SHOWN(0), "Playlist 1", 0), RV_SETTING_BOOL(KEY_SHOWN(1), "Playlist 2", 0),
    RV_SETTING_BOOL(KEY_SHOWN(2), "Playlist 3", 0), RV_SETTING_BOOL(KEY_SHOWN(3), "Playlist 4", 0),
    RV_SETTING_BOOL(KEY_SHOWN(4), "Playlist 5", 0), RV_SETTING_BOOL(KEY_SHOWN(5), "Playlist 6", 0),
    RV_SETTING_BOOL(KEY_SHOWN(6), "Playlist 7", 0), RV_SETTING_BOOL(KEY_SHOWN(7), "Playlist 8", 0),
};

static void unload(void)
{
    release_snapshot();
}

static const struct rv_descriptor extension = {
    .size = sizeof extension,
    .unload = unload,
    .setting_changed = setting_changed,
    RV_SETTINGS(settings),
    RV_SCREENS(screens),
    RV_ENTRIES(entries),
};

const struct rv_descriptor *rv_module_entry(rv_extension_handle handle)
{
    self = handle;
    return &extension;
}
