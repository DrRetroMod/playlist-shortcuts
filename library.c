/* SPDX-License-Identifier: GPL-3.0-only */

/* Built as ARM: it calls Apple's library model, and some of Apple's routines
 * return with `mov pc, lr`, which would land a Thumb caller in ARM state.
 * Nothing here calls the module's own Thumb functions (rv_libc's memcpy and
 * the like), because ld would route such a call through an interworking stub
 * the RVX loader does not relocate.
 *
 * How the firmware maps playlists (OSOS 2.0.5, disassembled):
 * - The library's lists live on the browser's owner at +0xf64, the library
 *   itself at index 0, then the playlists.
 * - GameMetadata_LibraryGetPlaylistAt(lib, k) is list k + 1 (LibraryBrowser
 *   vtable +0x27c adds one and calls +0x288).
 * - GameMetadata_LibrarySelectPlaylist (vtable +0x1ec) finds that index and
 *   calls MediaBrowser_SelectListIndex(browser, index), which library_open
 *   calls directly on its own model.
 * - Database order (vtable +0xf0, GameMetadata_LibrarySetDatabaseOrder) keeps
 *   a playlist's own order, as the app SDK's EAPP_MEDIA_ORDER_LIST does. */

#include "library.h"
#include "osos-2.0.5.h"
#include "rv_api.h"

/* Kinds a playlist's song list shows: music, podcasts and audiobooks, the
 * bits GameMediaKind and MediaKind share. */
#define AUDIO_KINDS (MediaKind_Music | MediaKind_Podcast | MediaKind_Audiobook)

static void copy_name(int32_t playlist, char *name)
{
    uint32_t length = NAME_BYTES - 1;
    name[0] = 0;
    GameMetadata_PlaylistCopyName(playlist, name, &length);
    name[length < NAME_BYTES - 1 ? length : NAME_BYTES - 1] = 0;
}

/* The GameMetadata index of playlist `id`, -1 when absent; its name into
 * `name` when `name` is not NULL. */
static int find(int32_t library, uint64_t id, char *name)
{
    uint32_t count = GameMetadata_LibraryGetPlaylistCount(library);
    for (uint32_t k = 0; k < count; k++) {
        int32_t playlist = GameMetadata_LibraryGetPlaylistAt(library, k);
        if (playlist < 0)
            continue;
        int match = GameMetadata_PlaylistIsValid(playlist) &&
                    GameMetadata_PlaylistGetPersistentId(playlist) == id;
        if (match && name)
            copy_name(playlist, name);
        GameMetadata_PlaylistDestroy(playlist);
        if (match)
            return (int)k;
    }
    return -1;
}

uint32_t library_read(struct playlist *out, uint32_t capacity)
{
    int32_t library = GameMetadata_LibraryCreate();
    if (library < 0)
        return 0;
    uint32_t count = GameMetadata_LibraryGetPlaylistCount(library), n = 0;
    for (uint32_t k = 0; k < count && n < capacity; k++) {
        int32_t playlist = GameMetadata_LibraryGetPlaylistAt(library, k);
        if (playlist < 0)
            continue;
        if (GameMetadata_PlaylistIsValid(playlist) &&
            !GameMetadata_PlaylistIsLibrary(playlist)) {
            struct playlist *entry = &out[n];
            entry->id = GameMetadata_PlaylistGetPersistentId(playlist);
            copy_name(playlist, entry->name);
            if (entry->id && entry->name[0])
                n++;
        }
        GameMetadata_PlaylistDestroy(playlist);
    }
    GameMetadata_LibraryDestroy(library);
    return n;
}

int library_name(uint64_t id, char *name)
{
    int32_t library = GameMetadata_LibraryCreate();
    if (library < 0)
        return 0;
    int found = find(library, id, name) >= 0;
    GameMetadata_LibraryDestroy(library);
    return found;
}

typedef void (*model_method)(void *model);
typedef void (*kinds_method)(void *model, uint32_t include, uint32_t exclude);
typedef void (*push_method)(void *controller, void *screen);

/* As Cover Grid opens an album and the stock Playlists list a playlist: pick
 * the list on a model of the shared browser, title the song list, clear its
 * saved row and push it on the model. */
int library_open(uint64_t id, const char *title, void *controller)
{
    int32_t library = GameMetadata_LibraryCreate();
    if (library < 0)
        return 0;
    int k = find(library, id, NULL);
    GameMetadata_LibraryDestroy(library);
    if (k < 0)
        return 0;

    void *model = LibraryBrowser_Create(0);
    if (!model)
        return 0;
    /* The reference owns the model: releasing the last one deletes it. */
    void *reference = NULL;
    LibraryModelRef_Init(&reference, model, 0);
    RV_METHOD(model, LibraryBrowser_kind_masks_method, kinds_method)(model, AUDIO_KINDS, 0);
    RV_METHOD(model, LibraryBrowser_order_selector_5_method, model_method)(model);
    void *browser = RV_FIELD(model, LibraryBrowser_browser, void *);
    int pushed = 0;
    if (browser && MediaBrowser_SelectListIndex(browser, (uint32_t)k + 1) == 0) {
        _Alignas(uint32_t) uint8_t storage[NativeString_bytes];
        struct NativeString *string = (struct NativeString *)storage;
        NativeString_InitUtf8(string, title);
        MediaListSelection_SetTitle(MediaListSelection_GetInstance(), string);
        NativeString_Destroy(string);
        UI_SetScreenState(UI_GetLayoutManager(), RES_MediaLists_Songs_Screen, 0, 0, 0, 0);
        void *screen = UI_CreateScreenController(
            UI_GetControllerRegistry(), RES_MediaLists_Songs_Screen,
            RES_MediaLists_Songs_Plain_Layout, Transition_ForegroundPush);
        if (screen) {
            LibraryModelRef_Assign((uint8_t *)screen + MediaListController_model,
                                   &reference);
            RV_METHOD(controller, ScreenController_push_method, push_method)(controller,
                                                                             screen);
            pushed = 1;
        }
    }
    LibraryModelRef_Release(&reference);
    return pushed;
}
