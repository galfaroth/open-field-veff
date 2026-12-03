// veffrack.h: veffchop 11's second drum engine, 'veffdrumrack', on the same card (so the copy of a key's sound is
// shared with veffchop's EDIT: COPY on one page, PASTE on the other). Included by veffchop.cpp after its own code.
//
// A drum rack: each of the 24 keys plays a WAV file of a category. Two sources, both read:
//  - the disk mode (MTP): seven shown folders, kicks snares hats claps percs toms fxhits, one level, 64 files each
//    (op1f_list / op1f_read: the base's own helpers);
//  - the tree: user/pf/veffrack/<CATEGORY>/<any subfolders>/*.wav, copied in the bootloader's drive mode. Each top
//    folder is a category (merged with the disk mode's one of the same stem: KICK and kicks), any depth under it. Read
//    with the firmware's own folder and file calls of OS 1.7.3 (docs/firmware-interfaces.md), by address.
// The slot's sample is cut into 24 equal segments of capacity / 24 frames (0.83 s stereo); a key's file is decoded
// (PCM 8/16/24/32 bit or float, any channels, any rate, nearest-sample to 44.1 kHz) into its segment, cut with a
// short fade where longer, and the key's start/end set to it. After a load the unit is asked to keep the sample
// (op1f_sample_changed) at the next key-thread event of the page.
//
// Knobs: 1 the selected key's category (press: a random file of it), 2 the file in the category (loaded once the
// knob rests), 3 the selected key (striking a key selects it too), 4 press: RANDOMIZE all 24 keys from their
// categories. Shift and press 1: COPY the key's sound, 2: PASTE the copy onto the key, 3: list the folders again,
// 4: the categories back to the default layout. The assignment is kept in the private folder's rack.txt.

namespace rack {
enum { MTP_CATS = 7, CATS = 32, FOLDER0 = 1, PATH = 120, CAT_NAME = 16, MAXFILES = 4096, LIST_ROOM = 64 * 40,
       RESTING_MS = 300, SAVE_MS = 2000, WAV_ROOM = 2 * 1024 * 1024, FADE = 256, DEPTH = 6, SCAN_BUDGET = 48 };
static const char* const MTP_NAME[MTP_CATS] = { "kicks", "snares", "hats", "claps", "percs", "toms", "fxhits" };
enum { ANY = 0xff };                                    // DEFAULT_CAT's mark for ANY: a file of any category of the tree's own
static const u8 DEFAULT_CAT[KEYS] = { 0, 0, 1, 1, 3, 2, 2,   0, 4, 1, 5, 2,   0, 4, 5, 2, 5, 3, 2,   4, 6, 6, ANY, ANY };
static const char ANY_NAME[] = "ANY";
static const char TREE[] = "user/pf/veffrack";

struct Cat { char name[CAT_NAME]; char dir[CAT_NAME * 3]; u32 mtp, first, count; };   // mtp: its folder + 1, 0 none
struct Mem {                                             // the memory ask (ask 3)
    Cat cat[CATS];
    u32 cats;
    char path[MAXFILES][PATH];                           // a disk-mode file: its name; a tree file: its whole path
    u8 src[MAXFILES];                                    // 0 disk mode, 1 tree
    u16 order[MAXFILES];                                 // each category's files sorted by path
    u32 files;
    char list[LIST_ROOM];
    char key_cat[SLOTS][KEYS][CAT_NAME];                 // a key's category, by name (kept over a new listing)
    char file[SLOTS][KEYS][PATH];
    u32 valid[SLOTS];
    char text[SLOTS * KEYS * (PATH + CAT_NAME + 8) + 64];   // rack.txt
    u8 wav[WAV_ROOM];
};
}  // namespace rack

// ---------------------------------------------------------------- the firmware's file calls (OS 1.7.3)
#ifdef VEFFCHOP_HOST
void* host_dir_open(const char*); void* host_dir_next(void*); int host_dir_close(void*);
int host_fopen(const char*, const char*); int host_fread(void*, int, int, int); void host_fclose(int);
static inline void* fw_dir_open(const char* p) { return host_dir_open(p); }
static inline void* fw_dir_next(void* h) { return host_dir_next(h); }
static inline int fw_dir_close(void* h) { return host_dir_close(h); }
static inline int fw_fopen(const char* p, const char* m) { return host_fopen(p, m); }
static inline int fw_fread(void* d, int s, int n, int f) { return host_fread(d, s, n, f); }
static inline void fw_fclose(int f) { host_fclose(f); }
#else
typedef void* (*DirOpen)(const char*); typedef void* (*DirNext)(void*); typedef int (*DirClose)(void*);
typedef int (*FOpen)(const char*, const char*); typedef int (*FRead)(void*, int, int, int); typedef void (*FClose)(int);
static inline void* fw_dir_open(const char* p) { return ((DirOpen)0x8c051e28u)(p); }
static inline void* fw_dir_next(void* h) { return ((DirNext)0x8c0a4bd0u)(h); }
static inline int fw_dir_close(void* h) { return ((DirClose)0x8c0a57d4u)(h); }
static inline int fw_fopen(const char* p, const char* m) { return ((FOpen)0x8fc22180u)(p, m); }
static inline int fw_fread(void* d, int s, int n, int f) { return ((FRead)0x8fc2214cu)(d, s, n, f); }
static inline void fw_fclose(int f) { ((FClose)0x8fc220a0u)(f); }
#endif
enum { DT_FOLDER = 4, DT_FILE = 8, DIRENT_TYPE = 10, DIRENT_NAME = 11 };

static rack::Mem* rk;
static volatile u32 rack_where, rack_how;
static volatile int rk_turned[4];
static volatile u32 rk_pressed[4], rk_pressed_shift[4];
static volatile u32 rk_struck;                           // (count << 8) | key number
static volatile u32 rk_keep_wanted, rk_keep_answer, rk_keep_asked;   // the frame wants a keep; the input asks it

static inline int rack_up() {
    const u32 w = rack_where;
    return (rack_how & (u32)OP1F_SHOWN_UP) && w >= (u32)OP1F_PLACE_DRUM && w < (u32)OP1F_PLACE_DRUM + (u32)SLOTS;
}
extern "C" void veffrack_shown(unsigned where, unsigned how) OP1F_NAMED("veffrack_shown");
extern "C" void veffrack_shown(unsigned where, unsigned how) { rack_where = where; rack_how = how; }

static int rack_input(const Op1fInput* e) {
    // the keep, asked from an event on the key thread (docs/drum-engine.md: a sample written in the frame function)
    if (rk_keep_wanted && e->thread == (u32)OP1F_KEY_THREAD) {
        const u32 place = rk_keep_wanted;
        rk_keep_wanted = 0;
        rk_keep_answer = (u32)op1f_sample_changed(&op1f_card_veffchop, (unsigned)RACK_ASK, place);
        rk_keep_asked = rk_keep_asked + 1u;
    }
    if (e->what != (u32)OP1F_TURN && e->key >= (u32)KEYBOARD_LO && e->key <= (u32)KEYBOARD_HI) {
        if (e->key != (u32)SHIFT_KEY && (e->what == (u32)OP1F_DOWN || e->what == (u32)OP1F_DOWN_SHIFT))
            rk_struck = (((rk_struck >> 8) + 1u) << 8) | (e->key & 0xffu);
        return 0;
    }
    if (e->what == (u32)OP1F_TURN) {
        if (e->key > 3u) return 0;
        rk_turned[e->key] = rk_turned[e->key] + e->turn;
        return 1;
    }
    if (e->key >= 54u && e->key <= 57u) {
        if (e->what == (u32)OP1F_UP) return 1;
        const int shift = e->shift || e->what == (u32)OP1F_DOWN_SHIFT || shift_held;
        if (shift) rk_pressed_shift[e->key - 54u] = rk_pressed_shift[e->key - 54u] + 1u;
        else rk_pressed[e->key - 54u] = rk_pressed[e->key - 54u] + 1u;
        return 1;
    }
    return 0;
}

static struct {
    u32 loaded_txt, sel, rnd, disk_was;
    int seen[4], rest[4];
    u32 pseen[4], psseen[4], struck_seen;
    u32 browse_pending, browse_at;
    u32 pending[SLOTS];                                  // keys to (re)load, a bit each
    u32 dirty_txt, dirty_at, keep_slot_bits, keep_seen;
    u32 note_at; const char* note;
    u32 loads, fails;
    u32 heard_was, hit_at[KEYS];                         // the voices heard at the last paint, and when each key began
    // the listing, over frames: 0 not begun, 1 the tree's top, 2 the categories one by one, 3 done
    u32 scan, scan_cat, depth, scan_ms, listed_once;
    void* dir[rack::DEPTH];
    u32 dir_len[rack::DEPTH];
    char at[rack::PATH + 48];
} rs;

static u32 rk_rand() { rs.rnd = rs.rnd * 1664525u + 1013904223u; return rs.rnd >> 8; }
static u32 rk_mod(u32 v, u32 n) { return n ? v - udiv(v, n) * n : 0u; }
static void rk_say(const char* t, u32 ms) { rs.note = t; rs.note_at = ms | 1u; }
static u32 rk_slot() { const u32 w = rack_where; return w >= (u32)OP1F_PLACE_DRUM && w < (u32)OP1F_PLACE_DRUM + 8u ? w - (u32)OP1F_PLACE_DRUM : 0u; }
static u32 rk_len(const char* s) { u32 l = 0; while (s[l]) ++l; return l; }
static void rk_copy_text(char* to, const char* from, u32 room) {
    u32 i = 0;
    for (; from[i] && i + 1u < room; ++i) to[i] = from[i];
    to[i] = 0;
}
static int rk_same(const char* a, const char* b) { while (*a && *a == *b) { ++a; ++b; } return *a == *b; }
static char rk_lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static char rk_upper(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }
static int rk_cmp(const char* a, const char* b) {       // case left out
    while (*a && rk_lower(*a) == rk_lower(*b)) { ++a; ++b; }
    return (int)(u8)rk_lower(*a) - (int)(u8)rk_lower(*b);
}
// The same name, case left out, with or without an s behind (KICK and kicks, HATS and hats; HATSO is its own).
static int rk_stem(const char* a, const char* b) {
    u32 i = 0;
    while (a[i] && b[i] && rk_lower(a[i]) == rk_lower(b[i])) ++i;
    if (!a[i] && !b[i]) return 1;
    return (!a[i] && rk_lower(b[i]) == 's' && !b[i + 1]) || (!b[i] && rk_lower(a[i]) == 's' && !a[i + 1]);
}
static int rk_has_dot_ext(const char* n) {               // ".xyz" of 1 to 4 letters at its end: a file's
    const u32 l = rk_len(n);
    for (u32 k = 1; k <= 5u && k < l; ++k) if (n[l - k] == '.') return 1;
    return 0;
}
static int rk_wav_name(const char* n) {                  // .wav, any case
    const u32 l = rk_len(n);
    if (l < 5) return 0;
    const char* x = n + l - 4;
    return x[0] == '.' && (x[1] | 32) == 'w' && (x[2] | 32) == 'a' && (x[3] | 32) == 'v';
}

// File i (0..count-1) of a category, in its sorted order; -1 past the end.
static int rk_file(u32 cat, u32 i) {
    if (cat >= rk->cats || i >= rk->cat[cat].count) return -1;
    if (rk->cat[cat].first == 0xffffffffu) {             // ANY: the files of the categories only the tree has, in turn
        for (u32 c = 0; c < rk->cats; ++c) {
            const rack::Cat& k = rk->cat[c];
            if (k.mtp || k.first == 0xffffffffu) continue;
            if (i < k.count) return rk->order[k.first + i];
            i -= k.count;
        }
        return -1;
    }
    return rk->order[rk->cat[cat].first + i];
}
static int rk_cat_of(const char* name) {
    for (u32 c = 0; c < rk->cats; ++c) if (rk_same(rk->cat[c].name, name)) return (int)c;
    return -1;
}
static u32 rk_key_cat(u32 slot, u32 key) { const int c = rk_cat_of(rk->key_cat[slot][key]); return c < 0 ? 0u : (u32)c; }
static int rk_index(u32 cat, const char* path) {
    for (u32 i = 0; i < (cat < rk->cats ? rk->cat[cat].count : 0u); ++i) if (rk_same(rk->path[rk_file(cat, i)], path)) return (int)i;
    return -1;
}

// ---------------------------------------------------------------- the listing
static void rk_add(u32 src, const char* a, const char* b) {   // a file: a and b joined
    if (rk->files >= (u32)rack::MAXFILES) return;
    char* p = rk->path[rk->files];
    u32 i = 0;
    for (; *a && i + 1u < (u32)rack::PATH; ++a) p[i++] = *a;
    for (; *b && i + 1u < (u32)rack::PATH; ++b) p[i++] = *b;
    p[i] = 0;
    if (*b) return;                                      // a path too long for the room: left out
    rk->src[rk->files] = (u8)src;
    rk->order[rk->files] = (u16)rk->files;
    ++rk->files;
}

static void rk_sort(u32 cat) {                           // insertion sort of the category's order by path
    u16* o = rk->order + rk->cat[cat].first;
    const u32 n = rk->cat[cat].count;
    for (u32 i = 1; i < n; ++i) {
        const u16 v = o[i];
        u32 j = i;
        while (j && rk_cmp(rk->path[o[j - 1u]], rk->path[v]) > 0) { o[j] = o[j - 1u]; --j; }
        o[j] = v;
    }
}

static void rk_scan_begin() {
    for (u32 d = 0; d < rs.depth; ++d) fw_dir_close(rs.dir[d]);
    rs.depth = 0;
    rk->cats = 0; rk->files = 0;
    for (u32 c = 0; c < (u32)rack::MTP_CATS; ++c) {
        rack::Cat& k = rk->cat[rk->cats++];
        u32 i = 0;
        for (const char* n = rack::MTP_NAME[c]; *n; ++n) k.name[i++] = rk_upper(*n);
        k.name[i] = 0; k.dir[0] = 0; k.mtp = c + 1u; k.first = 0; k.count = 0;
    }
    rs.scan = 1; rs.scan_cat = 0;
}

static int rk_is_folder(const char* dir, const char* name);

// The tree's top folders: each a category, or the disk mode's category of its stem.
static void rk_scan_top() {
    void* h = fw_dir_open(rack::TREE);
    u32 seen = 0;
    if (h) {
        const u8* e;
        while ((e = (const u8*)fw_dir_next(h)) != 0 && seen < 256u) {
            ++seen;
            const char* name = (const char*)e + DIRENT_NAME;
            if (seen <= 4u) op1f_log(3, LOG_FILE, 50, "veffrack: tree entry '%s' type %u", name, (u32)e[DIRENT_TYPE]);
            if (name[0] == '.' || name[0] == '_' || rk_wav_name(name) || rk_len(name) + 1u > (u32)rack::CAT_NAME * 3u) continue;
            if (!rk_is_folder(rack::TREE, name)) continue;
            int c = -1;
            for (u32 k = 0; k < rk->cats && c < 0; ++k) if (!rk->cat[k].dir[0] && rk_stem(rk->cat[k].name, name)) c = (int)k;
            if (c < 0) {
                if (rk->cats >= (u32)rack::CATS) continue;
                c = (int)rk->cats++;
                rack::Cat& k = rk->cat[c];
                u32 i = 0;
                for (; name[i] && i + 1u < (u32)rack::CAT_NAME; ++i) k.name[i] = rk_upper(name[i]);
                k.name[i] = 0; k.mtp = 0; k.first = 0; k.count = 0;
            }
            rk_copy_text(rk->cat[c].dir, name, (u32)rack::CAT_NAME * 3u);
        }
        fw_dir_close(h);
    }
    op1f_log(3, LOG_FILE, 48, "veffrack: the tree %s/: %s, %u categories", rack::TREE, h ? "read" : "not there", rk->cats);
}

// A folder or not: d_type is not to be counted on (the unit's yaffs answered no 4 for a folder), so the entry is
// opened as one: a folder opens, a file does not.
static int rk_is_folder(const char* dir, const char* name) {
    u32 i = 0;
    for (; *dir && i + 2u < (u32)rack::PATH; ++dir) rs.at[i++] = *dir;
    rs.at[i++] = '/';
    for (; *name && i + 1u < (u32)rack::PATH; ++name) rs.at[i++] = *name;
    rs.at[i] = 0;
    void* h = fw_dir_open(rs.at);
    if (h) fw_dir_close(h);
    return h != 0;
}

// Push a folder onto the walk: rs.at holds its path.
static int rk_push() {
    if (rs.depth >= (u32)rack::DEPTH) return 0;
    void* h = fw_dir_open(rs.at);
    if (!h) return 0;
    rs.dir[rs.depth] = h; rs.dir_len[rs.depth] = rk_len(rs.at); ++rs.depth;
    return 1;
}

// One category's files, a budget of entries a frame. Answers 1 when the category is done.
static int rk_scan_cat(u32 c, u32& budget) {
    rack::Cat& k = rk->cat[c];
    if (!rs.depth && k.first == 0xffffffffu) return 1;   // (never: first is set below)
    if (!rs.depth && k.count == 0 && k.first == 0) {
        k.first = rk->files;
        if (k.mtp) {                                     // the disk mode's folder, at once
            const int n = op1f_list(&op1f_card_veffchop, (unsigned)(rack::FOLDER0 + k.mtp - 1u), rk->list, (unsigned)rack::LIST_ROOM);
            const char* p = rk->list;
            for (int i = 0; i < n; ++i) { if (rk_wav_name(p)) rk_add(0, p, ""); p += rk_len(p) + 1u; }
        }
        if (k.dir[0]) {
            u32 i = 0;
            for (const char* t = rack::TREE; *t; ++t) rs.at[i++] = *t;
            rs.at[i++] = '/';
            for (const char* t = k.dir; *t; ++t) rs.at[i++] = *t;
            rs.at[i] = 0;
            rk_push();
        }
        k.count = rk->files - k.first;
        if (!rs.depth) return 1;
    }
    while (rs.depth && budget) {
        --budget;
        const u32 d = rs.depth - 1u;
        const u8* e = (const u8*)fw_dir_next(rs.dir[d]);
        if (!e) { fw_dir_close(rs.dir[d]); --rs.depth; continue; }
        const char* name = (const char*)e + DIRENT_NAME;
        if (name[0] == '.' || name[0] == '_') continue;  // hidden, and the DAWs' caches (_wfCache)
        const u32 l = rs.dir_len[d];
        rs.at[l] = 0;
        if (rk_wav_name(name)) {
            rs.at[l] = '/'; rs.at[l + 1u] = 0;
            rk_add(1, rs.at, name);
            rs.at[l] = 0;
        } else if (!rk_has_dot_ext(name)) {               // a name with no extension may be a folder: opened to see
            if (l + 2u + rk_len(name) >= (u32)rack::PATH) continue;
            rs.at[l] = '/'; rk_copy_text(rs.at + l + 1u, name, (u32)rack::PATH);
            if (!rk_push()) rs.at[l] = 0;
        }
    }
    k.count = rk->files - k.first;
    return !rs.depth;
}

static void rk_scan_step(u32 ms) {
    if (rs.scan == 1) { rk_scan_top(); rs.scan = 2; rs.scan_cat = 0; for (u32 c = 0; c < rk->cats; ++c) { rk->cat[c].first = 0; rk->cat[c].count = 0; } return; }
    if (rs.scan != 2) return;
    u32 budget = (u32)rack::SCAN_BUDGET;
    while (budget && rs.scan_cat < rk->cats) {
        if (!rk_scan_cat(rs.scan_cat, budget)) return;
        rk_sort(rs.scan_cat);
        ++rs.scan_cat;
        --budget;
    }
    if (rs.scan_cat < rk->cats) return;
    if (rk->cats < (u32)rack::CATS) {                    // ANY last
        rack::Cat& a = rk->cat[rk->cats++];
        rk_copy_text(a.name, rack::ANY_NAME, (u32)rack::CAT_NAME);
        a.dir[0] = 0; a.mtp = 0; a.count = 0;
        for (u32 c = 0; c + 1u < rk->cats; ++c) if (!rk->cat[c].mtp) a.count += rk->cat[c].count;
        a.first = 0xffffffffu;
    }
    rs.scan = 3;
    op1f_log(3, LOG_FILE, 40, "veffrack: listed %u files in %u categories, %u ms", rk->files, rk->cats, ms - rs.scan_ms);
    for (u32 c = 0; c < rk->cats; ++c)
        op1f_log(3, LOG_FILE, 49, "veffrack: category %u %s: %u files (disk mode %s, tree %s)", c + 1u, rk->cat[c].name, rk->cat[c].count,
                 rk->cat[c].mtp ? rack::MTP_NAME[rk->cat[c].mtp - 1u] : "-", rk->cat[c].dir[0] ? rk->cat[c].dir : "-");
}

// ---------------------------------------------------------------- rack.txt: "slot key category<TAB>path" a line
static u32 rk_num(const char*& p) { u32 v = 0; while (*p >= '0' && *p <= '9') v = v * 10u + (u32)(*p++ - '0'); return v; }
static void rk_default(u32 s) {
    for (u32 k = 0; k < (u32)KEYS; ++k) {
        const u32 d = rack::DEFAULT_CAT[k];
        rk_copy_text(rk->key_cat[s][k], d == (u32)rack::ANY ? rack::ANY_NAME : rk->cat[d].name, (u32)rack::CAT_NAME);
        rk->file[s][k][0] = 0;
    }
}
static void rk_load_txt() {
    for (u32 s = 0; s < (u32)SLOTS; ++s) rk_default(s);
    const int n = op1f_read(&op1f_card_veffchop, 0, "rack.txt", rk->text, sizeof(rk->text) - 1u);
    if (n <= 0) return;
    rk->text[n] = 0;
    const char* p = rk->text;
    while (*p) {
        const u32 s = rk_num(p); if (*p == ' ') ++p;
        const u32 k = rk_num(p); if (*p == ' ') ++p;
        const int ok = s < (u32)SLOTS && k < (u32)KEYS;
        char* c = ok ? rk->key_cat[s][k] : 0; char* f = ok ? rk->file[s][k] : 0;
        u32 i = 0;
        while (*p && *p != '\t' && *p != '\n') { if (c && i + 1u < (u32)rack::CAT_NAME) c[i++] = *p; ++p; }
        if (c) c[i] = 0;
        if (*p == '\t') ++p;
        i = 0;
        while (*p && *p != '\n') { if (f && i + 1u < (u32)rack::PATH) f[i++] = *p; ++p; }
        if (f) f[i] = 0;
        if (ok) rk->valid[s] = 1;
        if (*p) ++p;
    }
    op1f_log(3, LOG_FILE, 41, "veffrack: rack.txt read, %d bytes", n);
}
static u32 rk_put(char* o, u32 at, u32 v) {
    char d[12]; int k = 0;
    do { const u32 t = udiv(v, 10u); d[k++] = (char)('0' + v - t * 10u); v = t; } while (v);
    while (k) o[at++] = d[--k];
    return at;
}
static void rk_save_txt() {
    char* o = rk->text; u32 at = 0;
    for (u32 s = 0; s < (u32)SLOTS; ++s) {
        if (!rk->valid[s]) continue;
        for (u32 k = 0; k < (u32)KEYS; ++k) {
            at = rk_put(o, at, s); o[at++] = ' '; at = rk_put(o, at, k); o[at++] = ' ';
            for (const char* t = rk->key_cat[s][k]; *t; ++t) o[at++] = *t;
            o[at++] = '\t';
            for (const char* f = rk->file[s][k]; *f; ++f) o[at++] = *f;
            o[at++] = '\n';
        }
    }
    const int r = op1f_write(&op1f_card_veffchop, 0, "rack.txt", o, at);
    op1f_log(3, LOG_FILE, 42, "veffrack: rack.txt written, %u bytes: %d", at, r);
}

// ---------------------------------------------------------------- the slot
struct RackWhere { u32 slot, data, stereo, table, cap, seg; };
static int rk_where(u32 slot, RackWhere& w) {
    Op1fSample got;
    if (slot >= (u32)SLOTS || op1f_sample_get(&op1f_card_veffchop, (u32)OP1F_PLACE_DRUM + slot, &got) != 0 || !got.data || got.stereo > 1u) return 0;
    w.slot = slot; w.data = (u32)(unsigned long)got.data; w.stereo = got.stereo;
    w.table = KEY_TABLE + slot * (u32)KIT_BYTES;
    if (!in(w.table, KIT_BYTES, DDR_LO, DDR_HI)) return 0;
    w.cap = capacity_of(w.stereo);
    const u32 room_bytes = (u32)edit::POOL_BYTES - (u32)edit::PAD_BYTES;
    const u32 pool = w.stereo ? room_bytes >> 2 : room_bytes >> 1;
    const u32 most = w.cap < pool ? w.cap : pool;
    w.seg = udiv(most, (u32)KEYS) & ~1u;
    return in(w.data, (u32)DATA_PAD + most * (w.stereo ? 4u : 2u), DDR_LO, DDR_HI);
}

// The key set to frames [start, start + n), the pair written in order (veffchop's write_key, the table of that slot).
static void rk_set_key(const RackWhere& w, u32 key, u32 n) {
    Where v; v.slot = w.slot; v.table = w.table; v.stereo = w.stereo;
    const u32 s0 = key * w.seg;
    write_key(v, key, s0, s0 + (n > 1u ? n - 1u : 1u));
}

// Frame i of the segment written (L, R; a mono slot takes their mean). Mono frames go two a word: `pair` keeps the even one.
static void rk_out(const RackWhere& w, u32 key, u32 i, int l, int r, u32& pair) {
    const u32 base = w.data + (u32)DATA_PAD, f = key * w.seg + i;
    if (w.stereo) { pool_wr32(base + f * 4u, (u32)(unsigned short)(short)l | ((u32)(unsigned short)(short)r << 16)); return; }
    const u32 m = (u32)(unsigned short)(short)((l + r) >> 1);
    if (!(i & 1u)) { pair = m; return; }
    pool_wr32(base + (f - 1u) * 2u, pair | (m << 16));
}

static u32 rd_le(const u8* p, u32 n) { u32 v = 0; for (u32 i = 0; i < n; ++i) v |= (u32)p[i] << (8u * i); return v; }
static int rk_float16(u32 b) {                          // an IEEE single as a 16-bit sample, held, no floating point
    const int e = (int)((b >> 23) & 0xffu);
    if (e < 100) return 0;
    const u32 m = (b & 0x7fffffu) | 0x800000u;
    const int sh = e - 135;                              // m * 2^(e - 127 - 23) * 32768
    int v = sh >= 0 ? (sh > 8 ? 32767 : (int)(m << sh)) : (int)(m >> (-sh > 31 ? 31 : -sh));
    if (v > 32767) v = 32767;
    return (b >> 31) ? -v : v;
}
static int rk_sample(const u8* p, u32 bps, u32 fmt) {
    if (bps == 1u) return ((int)p[0] - 128) << 8;
    if (bps == 2u) return (short)rd_le(p, 2);
    if (bps == 3u) return (short)rd_le(p + 1, 2);
    if (fmt == 3u) return rk_float16(rd_le(p, 4));
    return (short)rd_le(p + 2, 2);
}

// A WAV in rk->wav (`bytes`, maybe only its beginning) decoded into the key's segment. Answers the frames written, 0
// when it is no WAV we take.
static u32 rk_decode(const RackWhere& w, u32 key, u32 bytes) {
    const u8* b = rk->wav;
    if (bytes < 44u || rd_le(b, 4) != 0x46464952u || rd_le(b + 8, 4) != 0x45564157u) return 0;   // RIFF WAVE
    u32 at = 12, fmt = 0, ch = 0, rate = 0, bits = 0, data = 0, dbytes = 0;
    while (at + 8u <= bytes) {
        const u32 id = rd_le(b + at, 4), len = rd_le(b + at + 4, 4), body = at + 8u;
        if (id == 0x20746d66u && len >= 16u && body + 16u <= bytes) {            // "fmt "
            fmt = rd_le(b + body, 2); ch = rd_le(b + body + 2, 2); rate = rd_le(b + body + 4, 4); bits = rd_le(b + body + 14, 2);
            if (fmt == 0xfffeu && len >= 26u && body + 26u <= bytes) fmt = rd_le(b + body + 24, 2);   // the extensible's sub format
        } else if (id == 0x61746164u) {                                           // "data"
            data = body; dbytes = len > bytes - body ? bytes - body : len;
            break;
        }
        if (len > bytes) break;
        at = body + len + (len & 1u);
    }
    if (!data || (fmt != 1u && fmt != 3u) || ch < 1u || ch > 8u || rate < 4000u || rate > 192000u) return 0;
    if (fmt == 1u ? (bits != 8u && bits != 16u && bits != 24u && bits != 32u) : bits != 32u) return 0;
    const u32 bps = bits >> 3, frame_bytes = bps * ch, src = udiv(dbytes, frame_bytes);
    if (!src) return 0;
    const u32 step = udiv(rate << 10, 44100u);                                    // source frames a frame, Q10
    u32 n = src < 0x10000u ? udiv(src << 10, step) : udiv(src << 6, step) << 4;
    u32 fade = 0;
    if (n > w.seg) { n = w.seg; fade = (u32)rack::FADE; }
    u32 pair = 0;
    for (u32 i = 0; i < n; ++i) {
        u32 sf = (i * step) >> 10;
        if (sf >= src) sf = src - 1u;
        const u8* p = b + data + sf * frame_bytes;
        int l = rk_sample(p, bps, fmt), r = ch > 1u ? rk_sample(p + bps, bps, fmt) : l;
        if (fade && i + fade >= n) { const int g = (int)(n - i); l = (l * g) >> 8; r = (r * g) >> 8; }
        rk_out(w, key, i, l, r, pair);
    }
    if (n & 1u) rk_out(w, key, n, 0, 0, pair);
    return n;
}

// A tree file's beginning (as much as the room holds) into rk->wav. Answers the bytes, or below 0.
static int rk_read_tree(const char* path) {
    static const char RB[] = "rb";
    const int f = fw_fopen(path, RB);
    if (f < 0) return OP1F_NO_FILE;
    const int n = fw_fread(rk->wav, 1, (int)rack::WAV_ROOM, f);
    fw_fclose(f);
    return n;
}

// One key's file loaded now (a frame's work). Answers 1 when loaded.
static int rk_load_key(u32 slot, u32 key, u32 ms) {
    RackWhere w;
    if (!rk_where(slot, w)) { rk_say("NO SAMPLE HERE", ms); return 0; }
    const char* f = rk->file[slot][key];
    if (!f[0]) return 0;
    const int c = rk_cat_of(rk->key_cat[slot][key]);
    int n;
    if (f[0] == 'u' && f[1] == 's' && f[2] == 'e' && f[3] == 'r' && f[4] == '/') n = rk_read_tree(f);
    else if (c >= 0 && rk->cat[c].mtp) n = op1f_read(&op1f_card_veffchop, (unsigned)(rack::FOLDER0 + rk->cat[c].mtp - 1u), f, rk->wav, (unsigned)rack::WAV_ROOM);
    else n = OP1F_NO_FILE;
    const u32 got = n > 0 ? rk_decode(w, key, (u32)n) : 0u;
    if (!got) {
        ++rs.fails;
        rk_say(n == OP1F_TOO_LARGE ? "FILE TOO BIG" : n < 0 ? "NO FILE" : "NOT A WAV WE READ", ms);
        op1f_log(2, LOG_FILE, 43, "veffrack: slot %u key %u '%s': not loaded (read %d)", slot + 1u, key + 1u, f, n);
        return 0;
    }
    rk_set_key(w, key, got);
    ++rs.loads;
    rs.keep_slot_bits |= 1u << slot;
    op1f_log(3, LOG_FILE, 44, "veffrack: slot %u key %u <- %s '%s': %u frames%s", slot + 1u, key + 1u, rk->key_cat[slot][key], f, got,
             w.stereo ? "" : " (mono)");
    return 1;
}

static void rk_pick(u32 slot, u32 key, u32 idx) {
    const int i = rk_file(rk_key_cat(slot, key), idx);
    if (i < 0) return;
    rk_copy_text(rk->file[slot][key], rk->path[i], (u32)rack::PATH);
    rk->valid[slot] = 1;
    rs.pending[slot] |= 1u << key;
    rs.dirty_txt = 1;
}
static void rk_random_key(u32 slot, u32 key) {
    const u32 n = rk->cat[rk_key_cat(slot, key)].count;
    if (n) rk_pick(slot, key, rk_mod(rk_rand(), n));
}

// PASTE: the shared copy (veffchop's clip) into the key's segment.
static void rk_paste(u32 slot, u32 key, u32 ms) {
    RackWhere w;
    if (!st.clip_frames || st.copy_state) { rk_say("NOTHING COPIED", ms); return; }
    if (!rk_where(slot, w)) { rk_say("NO SAMPLE HERE", ms); return; }
    const short* clip = (const short*)op1f_memory(&op1f_card_veffchop, (unsigned)CLIP_ASK);
    if (!clip) return;
    const u32 n = st.clip_frames < w.seg ? st.clip_frames : w.seg;
    u32 pair = 0;
    for (u32 i = 0; i < n; ++i) {
        int l = clip[st.clip_stereo ? i * 2u : i], r = st.clip_stereo ? clip[i * 2u + 1u] : l;
        if (n < st.clip_frames && i + (u32)rack::FADE >= n) { const int g = (int)(n - i); l = (l * g) >> 8; r = (r * g) >> 8; }
        rk_out(w, key, i, l, r, pair);
    }
    if (n & 1u) rk_out(w, key, n, 0, 0, pair);
    rk_set_key(w, key, n);
    rk_copy_text(rk->file[slot][key], "(PASTED)", (u32)rack::PATH);
    rk->valid[slot] = 1; rs.dirty_txt = 1;
    rs.keep_slot_bits |= 1u << slot;
    rk_say("PASTED", ms);
    op1f_log(3, LOG_FILE, 45, "veffrack: pasted %u frames onto slot %u key %u", n, slot + 1u, key + 1u);
}

// COPY: the key's sound as it plays (its start/end) into the shared clip, by veffchop's own copy.
static void rk_copy(u32 slot, u32 key, u32 ms) {
    RackWhere w;
    if (!rk_where(slot, w)) { rk_say("NO SAMPLE HERE", ms); return; }
    st.ed_slot = slot; st.ed_key = key; st.ed_stereo = w.stereo; st.ed_data = w.data;
    st.ed_start = frame_of_q31(rd32(w.table + key * KEY_BYTES + 4), w.cap);
    st.ed_end = frame_of_q31(rd32(w.table + key * KEY_BYTES + 8), w.cap);
    if (st.ed_end <= st.ed_start) { rk_say("KEY IS EMPTY", ms); return; }
    copy_begin(ms);
    rk_say("COPIED", ms);
}

static void rack_frame(const Op1fFrame* now) {
    if (!rk) {
        rk = (rack::Mem*)op1f_memory(&op1f_card_veffchop, (unsigned)RACK_MEM_ASK);
        if (!rk) return;
        rs.rnd = now->ms * 2654435761u + 1u;
    }
    const u32 ms = now->ms;
    const int up = rack_up();
    if (now->disk) { rs.disk_was = 1; return; }
    if ((up && !rs.listed_once) || rs.disk_was) {        // listed when the page first comes up, and after the disk mode
        rs.listed_once = 1; rs.disk_was = 0; rs.scan_ms = ms;
        rk_scan_begin();
    }
    rs.disk_was = 0;
    if (rs.scan && rs.scan < 3u) { rk_scan_step(ms); if (rs.scan < 3u) return; }
    if (!rs.scan) return;
    if (!rs.loaded_txt) { rs.loaded_txt = 1; rk_load_txt(); }
    const u32 slot = rk_slot();
    if (up) {
        for (int i = 0; i < 4; ++i) {
            const int t = rk_turned[i], d = t - rs.seen[i];
            rs.seen[i] = t; rs.rest[i] += d;
            const int s = rs.rest[i] >= 0 ? (rs.rest[i] >> 10) : -((-rs.rest[i]) >> 10);
            rs.rest[i] -= s * 1024;
            if (!s) continue;
            const u32 k = rs.sel;
            if (i == 0) {
                const u32 c = (u32)clampi((int)rk_key_cat(slot, k) + s, 0, (int)rk->cats - 1);
                rk_copy_text(rk->key_cat[slot][k], rk->cat[c].name, (u32)rack::CAT_NAME);
                rk->valid[slot] = 1; rs.dirty_txt = 1;
            } else if (i == 1) {
                const u32 c = rk_key_cat(slot, k);
                if (!rk->cat[c].count) { rk_say("FOLDER EMPTY", ms); continue; }
                const int cur = rk_index(c, rk->file[slot][k]);
                const u32 idx = (u32)clampi((cur < 0 ? (s > 0 ? -1 : 0) : cur) + s, 0, (int)rk->cat[c].count - 1);
                rk_copy_text(rk->file[slot][k], rk->path[rk_file(c, idx)], (u32)rack::PATH);
                rs.browse_pending = 1; rs.browse_at = ms;
            } else if (i == 2) rs.sel = (u32)clampi((int)rs.sel + s, 0, KEYS - 1);
        }
        const u32 sk = rk_struck;
        if (sk != rs.struck_seen) { rs.struck_seen = sk; const int k = drum_key_of(sk & 0xffu); if (k >= 0) rs.sel = (u32)k; }
        for (int i = 0; i < 4; ++i) {
            const u32 p = rk_pressed[i], ps = rk_pressed_shift[i];
            const int hit = p != rs.pseen[i], hit_s = ps != rs.psseen[i];
            rs.pseen[i] = p; rs.psseen[i] = ps;
            if (hit && i == 0) { rk_random_key(slot, rs.sel); if (!rk->cat[rk_key_cat(slot, rs.sel)].count) rk_say("FOLDER EMPTY", ms); }
            if (hit && i == 3) {
                u32 n = 0;
                for (u32 k = 0; k < (u32)KEYS; ++k) if (rk->cat[rk_key_cat(slot, k)].count) { rk_random_key(slot, k); ++n; }
                rk_say(n ? "RANDOMIZED" : "NO FILES: FILL THE FOLDERS", ms);
                op1f_log(3, LOG_FILE, 46, "veffrack: slot %u randomized: %u keys", slot + 1u, n);
            }
            if (hit_s && i == 0) rk_copy(slot, rs.sel, ms);
            if (hit_s && i == 1) rk_paste(slot, rs.sel, ms);
            if (hit_s && i == 2) { rs.scan_ms = ms; rk_scan_begin(); rk_say("LISTING", ms); return; }
            if (hit_s && i == 3) { rk_default(slot); rk->valid[slot] = 1; rs.dirty_txt = 1; rk_say("DEFAULT LAYOUT", ms); }
        }
        if (rs.browse_pending && ms - rs.browse_at >= (u32)rack::RESTING_MS) {
            rs.browse_pending = 0; rk->valid[slot] = 1; rs.pending[slot] |= 1u << rs.sel; rs.dirty_txt = 1;
        }
    }
    // one key loaded a frame
    for (u32 s = 0; s < (u32)SLOTS; ++s) {
        if (!rs.pending[s]) continue;
        u32 k = 0;
        while (!(rs.pending[s] & (1u << k))) ++k;
        rs.pending[s] &= ~(1u << k);
        rk_load_key(s, k, ms);
        break;
    }
    if (rs.dirty_txt && !rs.dirty_at) rs.dirty_at = ms | 1u;
    if (rs.dirty_txt && ms - rs.dirty_at > (u32)rack::SAVE_MS) { rs.dirty_txt = 0; rs.dirty_at = 0; rk_save_txt(); }
    // the keep: once nothing is pending on that slot, asked at the next key-thread event of the page
    if (rs.keep_slot_bits && !rk_keep_wanted) {
        for (u32 s = 0; s < (u32)SLOTS; ++s)
            if ((rs.keep_slot_bits & (1u << s)) && !rs.pending[s]) { rs.keep_slot_bits &= ~(1u << s); rk_keep_wanted = (u32)OP1F_PLACE_DRUM + s; break; }
    }
    if (rk_keep_asked != rs.keep_seen) {
        rs.keep_seen = rk_keep_asked;
        op1f_log(3, LOG_FILE, 47, "veffrack: the unit asked to keep the sample: %d", (int)rk_keep_answer);
    }
}

// The name shown for a file: its path under the category's folder (subfolders kept), no .wav, in capitals, the end
// kept when too long.
static void rk_shown(const char* f, const rack::Cat& c, char* out, u32 room) {
    if (f[0] == 'u' && f[1] == 's' && f[2] == 'e' && f[3] == 'r' && f[4] == '/') {
        const u32 skip = rk_len(rack::TREE) + 1u + (c.dir[0] ? rk_len(c.dir) + 1u : 0u);
        if (rk_len(f) > skip) f += skip;
    }
    u32 len = rk_len(f);
    if (rk_wav_name(f)) len -= 4u;
    const u32 from = len + 1u > room ? len + 1u - room : 0u;
    u32 i = 0;
    for (u32 k = from; k < len; ++k) out[i++] = rk_upper(f[k]);
    out[i] = 0;
}

static void rack_paint(void* c, u32 ms, int shift) {
    op1f_paint_box(c, 0, 0, 480, 224, OP1F_COLOUR(0, 0, 0));
    char tag[32], v0[32], v1[32], v2[32], v3[32];
    tag[0] = 0;
    if (!rk) { veffui::text(c, WX, 70, "WAITING FOR MEMORY", VEFF_GREY, 3, 3); return; }
    if (rs.scan && rs.scan < 3u) {
        veffui::Column none[4];
        for (int i = 0; i < 4; ++i) { none[i].label = ""; none[i].value = ""; none[i].frac = -1; }
        veffui::page(c, "DRUMRACK", -1, none, "LISTING", 1);
        char t[32];
        put(t, put_num(t, 0, rk->files), " FILES");
        veffui::text(c, WX, 70, t, VEFF_GREY, 3, 3);
        return;
    }
    if (!rs.scan) { veffui::text(c, WX, 70, "T1 OF THE DRUM SAMPLER ONLY", VEFF_WHITE, 2, 2); return; }
    const u32 slot = rk_slot(), k = rs.sel, cat = rk_key_cat(slot, k);
    const rack::Cat& kc = rk->cat[cat];
    u32 pend = 0;
    for (u32 s = 0; s < (u32)SLOTS; ++s) pend |= rs.pending[s];
    if (rs.note && ms - rs.note_at < (u32)NOTE_MS) put(tag, 0, rs.note);
    else if (pend) put(tag, 0, "LOADING");
    else if (st.copy_state) put(tag, 0, "COPYING");
    veffui::Column col[4];
    if (shift) {
        put_num(v0, put(v0, 0, "COPY|KEY "), k + 1u);
        if (st.clip_frames) put(v1, put_ms(v1, put(v1, 0, "PASTE|"), st.clip_frames), ""); else put(v1, 0, "PASTE|NO COPY YET");
        put(v2, 0, "LIST|AGAIN"); put(v3, 0, "DEFAULT|LAYOUT");
        col[0].label = "SHIFT+PRESS"; col[0].value = v0; col[0].frac = -1;
        col[1].label = "SHIFT+PRESS"; col[1].value = v1; col[1].frac = -1;
        col[2].label = "SHIFT+PRESS"; col[2].value = v2; col[2].frac = -1;
        col[3].label = "SHIFT+PRESS"; col[3].value = v3; col[3].frac = -1;
    } else {
        rk_copy_text(v0, kc.name, 10u);
        const int idx = rk_index(cat, rk->file[slot][k]);
        if (kc.count) put_num(v1, put(v1, put_num(v1, 0, idx < 0 ? 0u : (u32)idx + 1u), "/"), kc.count);
        else put(v1, 0, "EMPTY");
        put_num(v2, put(v2, 0, "KEY "), k + 1u);
        put(v3, 0, "RANDOM");
        col[0].label = "FOLDER"; col[0].value = v0; col[0].frac = rk->cats > 1u ? (int)udiv(cat * 1024u, rk->cats - 1u) : 0;
        col[1].label = "FILE"; col[1].value = v1; col[1].frac = kc.count > 1u && idx >= 0 ? (int)udiv((u32)idx * 1024u, kc.count - 1u) : 0;
        col[2].label = "KEY"; col[2].value = v2; col[2].frac = (int)udiv(k * 1024u, (u32)KEYS - 1u);
        col[3].label = "PRESS"; col[3].value = v3; col[3].frac = 1024;
    }
    veffui::page(c, "DRUMRACK", -1, col, tag[0] ? tag : 0, 1);
    if (!rack_up()) { veffui::text(c, WX, 70, "T1 OF THE DRUM SAMPLER ONLY", VEFF_WHITE, 2, 2); return; }
    // the selected key's file
    char name[30];
    const char* f = rk->file[slot][k];
    rk_shown(f, kc, name, 28u);
    veffui::text(c, WX, 60, name[0] ? name : "NO FILE", name[0] ? VEFF_WHITE : VEFF_GREY, 2, 2);
    // what sounds now: the drum voices (lazy_tap.h: eight voices, the key each plays, the state word not 0 while it
    // sounds), a dot over each key heard; a key struck within the last 120 ms gets a bigger one
    u32 heard = 0;
    for (u32 v = 0; v < (u32)lazy::VOICES; ++v) {
        const u32 key = rd32(VOICE_KEYS + 4u * v);
        if (key < (u32)KEYS && rd32(VOICE0 + v * (u32)lazy::VOICE_BYTES + (u32)lazy::STATE_AT) != 0) heard |= 1u << key;
    }
    for (u32 q = 0; q < (u32)KEYS; ++q) {
        if (heard & (1u << q)) { if (!(rs.heard_was & (1u << q))) rs.hit_at[q] = ms | 1u; }
        const int fresh = rs.hit_at[q] && ms - rs.hit_at[q] < 120u;
        if (!(heard & (1u << q)) && !fresh) continue;
        const int x = WX + (int)q * CELL + ((CELL - 2) >> 1), y = STRIP_Y - 28;
        veffui::disc(c, x, y, fresh ? 5 : 3, fresh ? VEFF_PINK : VEFF_WHITE);
    }
    rs.heard_was = heard;
    // the 24 keys: their category's first letter, the selected one pink
    for (u32 q = 0; q < (u32)KEYS; ++q) {
        const int x = WX + (int)q * CELL;
        const int has = rk->file[slot][q][0] != 0;
        op1f_paint_box(c, x, STRIP_Y - 18, CELL - 2, STRIP_H + 18, q == k ? VEFF_PINK : has ? veffui::white(120) : VEFF_DARK);
        char t[2] = { rk->cat[rk_key_cat(slot, q)].name[0], 0 };
        const int tw = veffui::text_width(t, 2, 1);
        veffui::text(c, x + ((CELL - 2 - tw) >> 1), STRIP_Y - 4, t, has || q == k ? OP1F_COLOUR(8, 8, 8) : VEFF_GREY, 2, 1);
    }
}
