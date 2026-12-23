/*
 * gui.c - the window.  With ReAction (AmigaOS 3.5 and later) it has a row
 * of controls; without, or on a screen of our own, it is a plain window.
 * Menus and keys are the same in both.
 */
#include "player.h"
#include <stdio.h>
#include <string.h>
#include <classes/window.h>
#include <gadgets/button.h>
#include <gadgets/layout.h>
#include <gadgets/slider.h>
#include <gadgets/space.h>
#include <images/bevel.h>
#include <intuition/icclass.h>
#include <intuition/intuition.h>
#include <libraries/asl.h>
#include <libraries/gadtools.h>
#include <workbench/workbench.h>
#include <proto/asl.h>
#include <proto/dos.h>
#include <proto/button.h>
#include <proto/exec.h>
#include <proto/gadtools.h>
#include <proto/intuition.h>
#include <proto/layout.h>
#include <proto/slider.h>
#include <proto/space.h>
#include <proto/utility.h>
#include <proto/window.h>
#include <proto/wb.h>

struct Library *GadToolsBase, *AslBase, *WorkbenchBase;
struct Library *WindowBase, *LayoutBase, *ButtonBase, *SliderBase, *SpaceBase;

static int reaction;
static struct Window *win;
static Object *obj;                     /* window.class */
static struct Gadget *g_play, *g_stop, *g_time, *g_seek, *g_vol, *g_space, *g_root;
static struct Menu *menus;
static APTR visual;
static struct MsgPort *drops;
static struct AppWindow *app;
static struct FileRequester *asl;
static int last_play = -1, last_sec = -1, last_len = -1, last_vol = -1;
static char time_text[40];
static char drop_name[512];

enum { G_PLAY = 1, G_STOP, G_SEEK, G_VOL };
#define SEEK_MAX 1000

/* varargs as amiga.lib has them: tags on the stack are a tag list */
static APTR make(Class *c, ULONG tag, ...)
{
    return NewObjectA(c, NULL, (struct TagItem *)&tag);
}

static ULONG method(Object *o, ULONG id, ...)
{
    return CallHookPkt((struct Hook *)OCLASS(o), o, &id);
}

static void change(struct Gadget *g, ULONG tag, ...)
{
    if (g && win)
        SetGadgetAttrsA(g, win, NULL, (struct TagItem *)&tag);
}

static void close_classes(void)
{
    struct Library **b[5];
    int i;

    b[0] = &SpaceBase; b[1] = &SliderBase; b[2] = &ButtonBase;
    b[3] = &LayoutBase; b[4] = &WindowBase;
    for (i = 0; i < 5; i++) {
        if (*b[i])
            CloseLibrary(*b[i]);
        *b[i] = NULL;
    }
}

int gui_init(int plain)
{
    GadToolsBase = OpenLibrary((STRPTR)"gadtools.library", 39);
    AslBase = OpenLibrary((STRPTR)"asl.library", 38);
    WorkbenchBase = OpenLibrary((STRPTR)"workbench.library", 37);
    drops = CreateMsgPort();
    if (!plain) {
        /* the gadgets first, and no more after one is missing: opening
         * window.class without them can wait for ever */
        reaction =
            (LayoutBase = OpenLibrary((STRPTR)"gadgets/layout.gadget", 44))
            && (ButtonBase = OpenLibrary((STRPTR)"gadgets/button.gadget", 44))
            && (SliderBase = OpenLibrary((STRPTR)"gadgets/slider.gadget", 44))
            && (SpaceBase = OpenLibrary((STRPTR)"gadgets/space.gadget", 44))
            && (WindowBase = OpenLibrary((STRPTR)"window.class", 44));
        if (!reaction)
            close_classes();
    }
    return GadToolsBase != NULL && drops != NULL;
}

void gui_exit(void)
{
    if (asl)
        FreeAslRequest(asl);
    asl = NULL;
    close_classes();
    if (drops)
        DeleteMsgPort(drops);
    if (WorkbenchBase)
        CloseLibrary(WorkbenchBase);
    if (AslBase)
        CloseLibrary(AslBase);
    if (GadToolsBase)
        CloseLibrary(GadToolsBase);
}

struct Window *gui_window(void)
{
    return win;
}

/* ---- menus ---- */

static struct { int text; char *key; int what; long arg; } items[] = {
    { T_OPEN, "O", EV_OPEN, 0 }, { T_INFO, "I", EV_INFO, 0 },
    { T_ABOUT, "?", EV_ABOUT, 0 }, { -1, NULL, 0, 0 }, { T_QUIT, "Q", EV_QUIT, 0 },
    { -2, NULL, T_PLAYBACK, 0 },
    { T_PLAY, "P", EV_PLAY, 0 }, { T_STOP, "S", EV_STOP, 0 },
    { T_BACK, "B", EV_SKIP, -10 }, { T_FORWARD, "N", EV_SKIP, 10 },
    { -2, NULL, T_VIEW, 0 },
    { T_FULL, "F", EV_FULL, 0 }, { T_ORIGINAL, "1", EV_ORIGINAL, 0 },
    { -3, NULL, 0, 0 }
};

static void make_menus(void)
{
    static struct NewMenu nm[20];
    struct TagItem t[2];
    int i, n = 0;

    memset(nm, 0, sizeof(nm));
    nm[n].nm_Type = NM_TITLE;
    nm[n++].nm_Label = (STRPTR)text(T_PROJECT);
    for (i = 0; items[i].text != -3; i++, n++) {
        nm[n].nm_Type = items[i].text == -2 ? NM_TITLE : NM_ITEM;
        nm[n].nm_Label = items[i].text == -1 ? NM_BARLABEL
            : (STRPTR)text(items[i].text == -2 ? items[i].what : items[i].text);
        nm[n].nm_CommKey = (STRPTR)items[i].key;
        nm[n].nm_UserData = (APTR)i;
    }
    nm[n].nm_Type = NM_END;
    t[0].ti_Tag = GTMN_NewLookMenus; t[0].ti_Data = TRUE;
    t[1].ti_Tag = TAG_DONE;
    visual = GetVisualInfoA(win->WScreen, NULL);
    menus = visual ? CreateMenusA(nm, NULL) : NULL;
    if (menus && LayoutMenusA(menus, visual, t))
        SetMenuStrip(win, menus);
}

/* ---- opening ---- */

static int open_reaction(struct Screen *s, int own, int w, int h,
                         const char *title)
{
    static WORD none[] = { ~0, 0 };
    Object *row;

    g_play = make(BUTTON_GetClass(), GA_ID, G_PLAY, GA_RelVerify, TRUE,
                  GA_Text, text(T_PLAY), TAG_DONE);
    g_stop = make(BUTTON_GetClass(), GA_ID, G_STOP, GA_RelVerify, TRUE,
                  GA_Text, text(T_STOP), TAG_DONE);
    g_time = make(BUTTON_GetClass(), GA_ReadOnly, TRUE, GA_Text, "0:00 / 0:00",
                  BUTTON_BevelStyle, BVS_NONE, BUTTON_Transparent, TRUE, TAG_DONE);
    g_seek = make(SLIDER_GetClass(), GA_ID, G_SEEK, GA_RelVerify, TRUE,
                  SLIDER_Min, 0, SLIDER_Max, SEEK_MAX, SLIDER_Level, 0,
                  SLIDER_Orientation, SLIDER_HORIZONTAL, TAG_DONE);
    g_vol = make(SLIDER_GetClass(), GA_ID, G_VOL, GA_RelVerify, TRUE,
                 SLIDER_Min, 0, SLIDER_Max, 100, SLIDER_Level, 100,
                 SLIDER_Orientation, SLIDER_HORIZONTAL, TAG_DONE);
    g_space = make(SPACE_GetClass(), SPACE_MinWidth, 160, SPACE_MinHeight, 40,
                   TAG_DONE);
    row = make(LAYOUT_GetClass(), LAYOUT_Orientation, LAYOUT_ORIENT_HORIZ,
               LAYOUT_AddChild, g_play, CHILD_WeightedWidth, 0,
               LAYOUT_AddChild, g_stop, CHILD_WeightedWidth, 0,
               LAYOUT_AddChild, g_seek, CHILD_WeightedWidth, 80, 
               LAYOUT_AddChild, g_time, CHILD_WeightedWidth, 0,
                   CHILD_MinWidth, 116,
               LAYOUT_AddChild, g_vol, CHILD_WeightedWidth, 20, 
               TAG_DONE);
    g_root = make(LAYOUT_GetClass(), LAYOUT_Orientation, LAYOUT_ORIENT_VERT,
                  LAYOUT_DeferLayout, TRUE,
                  LAYOUT_AddChild, g_space,
                  LAYOUT_AddChild, row, CHILD_WeightedHeight, 0, TAG_DONE);
    obj = make(WINDOW_GetClass(),
               own ? WA_CustomScreen : WA_PubScreen, s,
               WA_Title, title,
               WA_InnerWidth, w, WA_InnerHeight, h + (h > 40 ? 24 : 0),
               own ? TAG_IGNORE : WINDOW_Position, WPOS_CENTERSCREEN,
               WA_Activate, TRUE, WA_DragBar, TRUE, WA_CloseGadget, TRUE,
               WA_DepthGadget, TRUE, WA_SizeGadget, TRUE,
               WA_SizeBBottom, TRUE, WA_NewLookMenus, TRUE,
               WA_IDCMP, IDCMP_RAWKEY | IDCMP_NEWSIZE | IDCMP_MENUPICK
                   | IDCMP_GADGETUP | IDCMP_CLOSEWINDOW | IDCMP_IDCMPUPDATE,
               WINDOW_Layout, g_root, TAG_DONE);
    if (!obj)
        return 0;
    win = (struct Window *)method(obj, WM_OPEN, NULL);
    if (!win) {
        DisposeObject(obj);
        obj = NULL;
        g_play = g_stop = g_time = g_seek = g_vol = g_space = g_root = NULL;
    }
    (void)none;
    return win != NULL;
}

static int open_plain(struct Screen *s, int own, int w, int h,
                      const char *title)
{
    struct TagItem t[20];
    int n = 0;

#define TAG(a, b) (t[n].ti_Tag = (a), t[n++].ti_Data = (ULONG)(b))
    TAG(own ? WA_CustomScreen : WA_PubScreen, s);
    TAG(WA_Activate, TRUE);
    TAG(WA_NewLookMenus, TRUE);
    TAG(WA_IDCMP, IDCMP_RAWKEY | IDCMP_NEWSIZE | IDCMP_MENUPICK
        | IDCMP_CLOSEWINDOW | IDCMP_MOUSEBUTTONS);
    if (own) {
        TAG(WA_Left, 0);
        TAG(WA_Top, 0);
        TAG(WA_Width, s->Width);
        TAG(WA_Height, s->Height);
        TAG(WA_Borderless, TRUE);
        TAG(WA_Backdrop, TRUE);
    } else {
        TAG(WA_Title, title);
        TAG(WA_InnerWidth, w);
        TAG(WA_InnerHeight, h);
        TAG(WA_AutoAdjust, TRUE);
        TAG(WA_DragBar, TRUE);
        TAG(WA_CloseGadget, TRUE);
        TAG(WA_DepthGadget, TRUE);
        TAG(WA_SizeGadget, TRUE);
        TAG(WA_SizeBBottom, TRUE);
        TAG(WA_MinWidth, 160);
        TAG(WA_MinHeight, 80);
    }
    TAG(TAG_DONE, 0);
    win = OpenWindowTagList(NULL, t);
    if (win && !own)
        WindowLimits(win, 0, 0, ~0, ~0);
    return win != NULL;
}

int gui_open(struct Display *d, struct DisplayWish *w, const char *title)
{
    struct Screen *lock, *s = display_screen(d, w, &lock);
    int ww = w->w > 0 ? w->w : 320, wh = w->h > 0 ? w->h : 8, r;

    if (!s)
        return 0;
    if (!d->own) {                      /* it has to fit on the screen */
        while (ww > s->Width - 40 || wh > s->Height - 80) {
            ww = ww * 3 / 4;
            wh = wh * 3 / 4;
        }
        if (reaction && ww < 320)
            ww = 320;
    }
    r = reaction && !d->own ? open_reaction(s, 0, ww, wh, title)
        : open_plain(s, d->own != NULL, ww, wh, title);
    if (lock)
        UnlockPubScreen(NULL, lock);
    if (!r) {
        display_close_screen(d);
        return 0;
    }
    make_menus();
    if (WorkbenchBase && !d->own)
        app = AddAppWindowA(0, 0, win, drops, NULL);
    last_play = last_sec = last_len = last_vol = -1;
    if (obj) {
        /* the margins of the layout: a picture must not shrink for them */
        gui_area(d, 0, 0);
        gui_original(d, ww, wh);
    }
    return 1;
}

void gui_close(struct Display *d)
{
    struct Message *m;

    if (!win)
        return;
    if (app)
        RemoveAppWindow(app);
    app = NULL;
    while ((m = GetMsg(drops)) != NULL)
        ReplyMsg(m);
    if (menus) {
        ClearMenuStrip(win);
        FreeMenus(menus);
    }
    menus = NULL;
    if (visual)
        FreeVisualInfo(visual);
    visual = NULL;
    if (obj)
        DisposeObject(obj);
    else
        CloseWindow(win);
    obj = NULL;
    win = NULL;
    g_play = g_stop = g_time = g_seek = g_vol = g_space = g_root = NULL;
    display_close_screen(d);
}

/* ---- events ---- */

ULONG gui_signals(void)
{
    return (win ? 1UL << win->UserPort->mp_SigBit : 0)
        | 1UL << drops->mp_SigBit;
}

static int key(struct Event *e, UWORD code)
{
    e->what = EV_NONE;
    switch (code) {
    case 0x40: e->what = EV_PLAY; break;                    /* space */
    case 0x45: e->what = EV_STOP; break;                    /* Esc */
    case 0x4E: e->what = EV_SKIP; e->arg = 10; break;       /* right */
    case 0x4F: e->what = EV_SKIP; e->arg = -10; break;      /* left */
    case 0x4C: e->what = EV_VOLSTEP; e->arg = 5; break;     /* up */
    case 0x4D: e->what = EV_VOLSTEP; e->arg = -5; break;    /* down */
    case 0x44: case 0x43: e->what = EV_FULL; break;         /* Return */
    case 0x10: e->what = EV_QUIT; break;                    /* Q */
    }
    return e->what != EV_NONE;
}

static int menu(struct Event *e, UWORD code)
{
    struct MenuItem *it = code == MENUNULL ? NULL : ItemAddress(menus, code);
    int i;

    if (!it)
        return 0;
    i = (int)GTMENUITEM_USERDATA(it);
    e->what = items[i].what;
    e->arg = items[i].arg;
    return 1;
}

static int dropped(struct Event *e)
{
    struct AppMessage *m;
    int r = 0;

    while (!r && (m = (struct AppMessage *)GetMsg(drops)) != NULL) {
        if (m->am_NumArgs > 0
            && NameFromLock(m->am_ArgList[0].wa_Lock, (STRPTR)drop_name,
                            sizeof(drop_name))
            && AddPart((STRPTR)drop_name, (STRPTR)m->am_ArgList[0].wa_Name,
                       sizeof(drop_name))) {
            e->what = EV_DROP;
            e->text = drop_name;
            r = 1;
        }
        ReplyMsg(&m->am_Message);
    }
    return r;
}

int gui_event(struct Display *d, struct Event *e)
{
    ULONG r, v;
    UWORD code;

    memset(e, 0, sizeof(*e));
    if (dropped(e))
        return 1;
    if (!win)
        return 0;
    if (obj) {
        while ((r = method(obj, WM_HANDLEINPUT, &code)) != WMHI_LASTMSG)
            switch (r & WMHI_CLASSMASK) {
            case WMHI_CLOSEWINDOW: e->what = EV_QUIT; return 1;
            case WMHI_NEWSIZE:     e->what = EV_SIZE; return 1;
            case WMHI_RAWKEY:
                if (key(e, r & WMHI_KEYMASK)) return 1;
                break;
            case WMHI_MENUPICK:
                if (menu(e, r & WMHI_MENUMASK)) return 1;
                break;
            case WMHI_GADGETUP:
                switch (r & WMHI_GADGETMASK) {
                case G_PLAY: e->what = EV_PLAY; return 1;
                case G_STOP: e->what = EV_STOP; return 1;
                case G_SEEK:
                    GetAttr(SLIDER_Level, (Object *)g_seek, &v);
                    e->what = EV_SEEK; e->arg = v; return 1;
                case G_VOL:
                    GetAttr(SLIDER_Level, (Object *)g_vol, &v);
                    e->what = EV_VOLUME; e->arg = v; return 1;
                }
            }
        return 0;
    }
    for (;;) {
        struct IntuiMessage *m = (struct IntuiMessage *)GetMsg(win->UserPort);
        ULONG class;

        if (!m)
            return 0;
        class = m->Class;
        code = m->Code;
        ReplyMsg(&m->ExecMessage);
        switch (class) {
        case IDCMP_CLOSEWINDOW: e->what = EV_QUIT; return 1;
        case IDCMP_NEWSIZE:     e->what = EV_SIZE; return 1;
        case IDCMP_RAWKEY:   if (key(e, code)) return 1; break;
        case IDCMP_MENUPICK: if (menu(e, code)) return 1; break;
        }
    }
}

void gui_area(struct Display *d, int vw, int vh)
{
    if (g_space) {
        struct IBox *b = NULL;
        GetAttr(SPACE_AreaBox, (Object *)g_space, (ULONG *)&b);
        if (b)
            display_area(d, win, b->Left, b->Top, b->Width, b->Height, vw, vh);
    } else if (win)
        display_area(d, win, win->BorderLeft, win->BorderTop,
                     win->Width - win->BorderLeft - win->BorderRight,
                     win->Height - win->BorderTop - win->BorderBottom, vw, vh);
}

/* Make the window as large as the film. */
void gui_original(struct Display *d, int vw, int vh)
{
    if (win && !d->own && vw && d->w)
        SizeWindow(win, vw - d->w, vh - d->h);
}

void gui_title(const char *title)
{
    static char copy[160];              /* Intuition keeps the pointer */

    snprintf(copy, sizeof(copy), "%s", title);
    if (win)
        SetWindowTitles(win, (STRPTR)copy, (STRPTR)-1);
}

static int put_time(char *b, int size, int s)
{
    return s >= 3600
        ? snprintf(b, size, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60)
        : snprintf(b, size, "%d:%02d", s / 60, s % 60);
}

void gui_show(int playing, int64_t pos, int64_t dur, int volume)
{
    int sec = (int)(pos / SECOND), len = (int)(dur / SECOND), n;

    if (!obj)
        return;
    if (playing != last_play)
        change(g_play, GA_Text, text(playing ? T_PAUSE : T_PLAY), TAG_DONE);
    if (volume != last_vol)
        change(g_vol, SLIDER_Level, volume, TAG_DONE);
    if (sec != last_sec || len != last_len) {
        n = put_time(time_text, sizeof(time_text), sec);
        if (len) {
            n += snprintf(time_text + n, sizeof(time_text) - n, " / ");
            put_time(time_text + n, sizeof(time_text) - n, len);
        }
        change(g_time, GA_Text, time_text, TAG_DONE);
        /* not while the user holds the knob */
        if (g_seek && !(g_seek->Flags & GFLG_SELECTED))
            change(g_seek, SLIDER_Level,
                   dur ? (long)(pos * SEEK_MAX / dur) : 0L, TAG_DONE);
    }
    last_play = playing; last_vol = volume; last_sec = sec; last_len = len;
}

/* ---- requesters ---- */

int gui_ask_file(char *name, int size)
{
    struct TagItem t[4];

    if (!AslBase)
        return 0;
    if (!asl)
        asl = AllocAslRequest(ASL_FileRequest, NULL);
    if (!asl)
        return 0;
    t[0].ti_Tag = ASLFR_TitleText; t[0].ti_Data = (ULONG)NAME;
    t[1].ti_Tag = ASLFR_RejectIcons; t[1].ti_Data = TRUE;
    t[2].ti_Tag = win ? ASLFR_Window : TAG_IGNORE; t[2].ti_Data = (ULONG)win;
    t[3].ti_Tag = TAG_DONE;
    if (!AslRequest(asl, t) || !asl->fr_File[0])
        return 0;
    snprintf(name, size, "%s", (char *)asl->fr_Drawer);
    return AddPart((STRPTR)name, asl->fr_File, size) != 0;
}

void gui_say(const char *title, const char *body)
{
    struct EasyStruct es;
    ULONG arg = (ULONG)body;

    es.es_StructSize = sizeof(es);
    es.es_Flags = 0;
    es.es_Title = (STRPTR)title;
    es.es_TextFormat = (STRPTR)"%s";
    es.es_GadgetFormat = (STRPTR)text(T_OK);
    EasyRequestArgs(win, &es, NULL, &arg);
}
