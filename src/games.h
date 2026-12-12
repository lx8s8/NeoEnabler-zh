/* GPL-3.0-only. Installed PS4 games with NeoEnabler patches, what a launch needs (Pro mode, 8 GiB) from the patches
   enabled in the ps-patch-system settings, and changes to those settings. Needs patch_sync.h (ps_read, ps_write,
   PS_DIR) and log_line(). */
#pragma once
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include "game_patches.h"

#ifndef APPMETA_DIR
#define APPMETA_DIR "/system_data/priv/appmeta"
#endif
#ifndef APPMETA_EXT_DIR
#define APPMETA_EXT_DIR APPMETA_DIR "/external"   /* games installed on an external drive */
#endif
#ifndef APP_DIR
#define APP_DIR "/user/app"
#endif
#ifndef PATCH_DIR
#define PATCH_DIR "/user/patch"
#endif
#define SETTINGS_XML PS_DIR "/!_settings.xml"
#define GAME_MAX_PATCHES 128

typedef struct {
    char tid[10], name[128], version[16];
    char game_ver[16], update_ver[16];
    int update;
    int count;
    gp_patch *patches;
    const char *issue;
    char supported[96];
} game_t;

/* Title IDs whose patches live in xml_orbis (ps-patch-system folder_for_title_id). */
static int game_tid(const char *s) {
    return strlen(s) == 9 && (!memcmp(s, "CUSA", 4) || !memcmp(s, "CUSB", 4)) &&
           strspn(s + 4, "0123456789") == 5;
}

#include "video_settings.h"

/* Use the same installation roots as ps-patch-system-zh. A merged update
   can live entirely in app.pkg without a separate patch directory. */
static const char *const meta_dirs[] = {
    APPMETA_DIR, APPMETA_EXT_DIR, "/user/appmeta", "/user/appmeta/external",
    "/mnt/ext0/user/appmeta", "/mnt/ext1/user/appmeta", NULL
};
static const char *const app_dirs[] = { APP_DIR, "/mnt/ext0/user/app", "/mnt/ext1/user/app", "/system_ex/app", NULL };
static const char *const patch_dirs[] = { PATCH_DIR, "/mnt/ext0/user/patch", "/mnt/ext1/user/patch", NULL };

static const char *appmeta_file(const char *tid, const char *file, char *path, size_t cap) {
    struct stat st;
    for (int i = 0; meta_dirs[i]; i++) {
        snprintf(path, cap, "%s/%.9s/%s", meta_dirs[i], tid, file);
        if (!stat(path, &st) && S_ISREG(st.st_mode) && st.st_size > 0) break;
    }
    return path;
}

static uint32_t game_be32(const unsigned char *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

/* Only the metadata entry of a package is needed, never its game data. */
static unsigned char *game_pkg_sfo(const char *path, size_t *len) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) return NULL;
    unsigned char head[0x20], e[32], *sfo = NULL;
    if (pread(fd, head, sizeof head, 0) == (ssize_t)sizeof head && game_be32(head) == 0x7f434e54) {
        uint32_t count = game_be32(head + 0x10), table = game_be32(head + 0x18);
        for (uint32_t i = 0; i < count && i < 4096; i++) {
            if (pread(fd, e, sizeof e, (off_t)table + (off_t)i * 32) != (ssize_t)sizeof e) break;
            if (game_be32(e) != 0x1000) continue;
            uint32_t size = game_be32(e + 20);
            if (!size || size > (64u << 10)) break;
            sfo = malloc(size);
            if (!sfo) break;
            if (pread(fd, sfo, size, game_be32(e + 16)) != (ssize_t)size) {
                free(sfo);
                sfo = NULL;
            } else *len = size;
            break;
        }
    }
    close(fd);
    return sfo;
}

typedef struct { char title[128], app[16], master[16]; } game_metadata;

static int game_read_metadata(const char *const *dirs, const char *tid, const char *pkg, game_metadata *m) {
    for (int i = 0; dirs[i]; i++) {
        char path[160];
        size_t len = 0;
        snprintf(path, sizeof path, "%s/%.9s/%s", dirs[i], tid, pkg ? "sce_sys/param.sfo" : "param.sfo");
        unsigned char *sfo = (unsigned char *)ps_read(path, 64 << 10, &len);
        if (!sfo && pkg) {
            snprintf(path, sizeof path, "%s/%.9s/%s", dirs[i], tid, pkg);
            sfo = game_pkg_sfo(path, &len);
        }
        if (!sfo) continue;
        char id[16];
        gp_sfo(sfo, len, "TITLE_ID", id, sizeof id);
        if (!id[0] || !strcmp(id, tid)) {
            if (!m->title[0]) gp_sfo(sfo, len, "TITLE", m->title, sizeof m->title);
            gp_sfo(sfo, len, "APP_VER", m->app, sizeof m->app);
            gp_sfo(sfo, len, "VERSION", m->master, sizeof m->master);
        }
        free(sfo);
        if (m->app[0] || m->master[0]) return 1;
    }
    return 0;
}

/* Use one version decision for the list, patch checkboxes and game lookup.
   Keep an explicit version from a modded release, even when no patch matches it. */
static int game_metadata_for(const char *tid, game_metadata *m) {
    if (!game_tid(tid)) return -1;
    if (game_read_metadata(meta_dirs, tid, NULL, m)) return 0;
    if (game_read_metadata(patch_dirs, tid, "patch.pkg", m)) return 0;
    return game_read_metadata(app_dirs, tid, "app.pkg", m) ? 0 : -1;
}

static int game_info(const char *tid, char *name, size_t name_cap, char *ver, size_t ver_cap) {
    game_metadata m = {0};
    int rc = game_metadata_for(tid, &m);
    snprintf(name, name_cap, "%s", m.title);
    snprintf(ver, ver_cap, "%s", gp_game_version(m.app, m.master));
    return rc;
}

static void game_versions(game_t *g) {
    game_metadata m = {0};
    game_metadata_for(g->tid, &m);
    snprintf(g->name, sizeof g->name, "%s", m.title);
    snprintf(g->version, sizeof g->version, "%s", gp_game_version(m.app, m.master));
    for (int i = 0; patch_dirs[i]; i++) {
        char path[160];
        struct stat st;
        snprintf(path, sizeof path, "%s/%.9s", patch_dirs[i], g->tid);
        if (!stat(path, &st) && S_ISDIR(st.st_mode)) {
            g->update = 1;
            break;
        }
    }
    if (!g->update) {
        snprintf(g->game_ver, sizeof g->game_ver, "%s", g->version);
        return;
    }
    snprintf(g->update_ver, sizeof g->update_ver, "%s", g->version);
    game_metadata base = {0};
    game_read_metadata(app_dirs, g->tid, "app.pkg", &base);
    snprintf(g->game_ver, sizeof g->game_ver, "%s", base.app[0] ? base.app : m.master);
}

static char *game_xml(const char *tid, char file[16], size_t *len) {
    char path[160];
    struct stat st;
    snprintf(file, 16, "%.9s.xml", tid);
    snprintf(path, sizeof path, "%s/%s", PS_DIR, file);
    if (stat(path, &st) || st.st_size <= 0 || st.st_size > PS_MAX_FILE) return NULL;
    return ps_read(path, (size_t)st.st_size, len);
}

/* The list of available versions is informational. Only gp_list selects entries. */
static void game_catalog_info(game_t *g, const char *xml, size_t len) {
    xm_block b;
    for (size_t pos = 0; xm_next(xml, len, pos, &b); pos = b.end) {
        if (!g->name[0]) gp_attr(xml, &b, "Title", g->name, sizeof g->name);
        if (!b.requires_len) continue;
        char version[96];
        gp_attr(xml, &b, "AppVer", version, sizeof version);
        if (!version[0] || strstr(g->supported, version)) continue;
        size_t used = strlen(g->supported);
        if (used + strlen(version) + 3 > sizeof g->supported) break;
        if (used) strcat(g->supported, ", ");
        strcat(g->supported, version);
    }
}

static gp_patch *game_entries(const char *tid, const char *ver, int *n, game_t *display) {
    char file[16];
    size_t len;
    *n = 0;
    char *xml = game_xml(tid, file, &len);
    if (!xml) {
        if (display) display->issue = "补丁文件缺失或无法读取";
        return NULL;
    }
    gp_patch *p = ver[0] ? malloc(sizeof(gp_patch) * GAME_MAX_PATCHES) : NULL;
    if (p) *n = gp_list(xml, len, file, ver, p, GAME_MAX_PATCHES);
    if (display) {
        int has_neo = 0;
        for (int i = 0; i < *n; i++) has_neo |= p[i].needs_pro || p[i].needs_120hz;
        if (!has_neo || !display->name[0]) game_catalog_info(display, xml, len);
        if (!has_neo) {
            if (!ver[0]) display->issue = "未读到游戏版本";
            else if (!p) display->issue = "读取补丁时内存不足";
            else if (display->supported[0]) display->issue = "版本不匹配";
            else display->issue = "本地 XML 缺少 NeoEnabler 条目";
            free(p);
            p = NULL;
            *n = 0;
        }
    }
    free(xml);
    return p;
}

static gp_patch *game_patches(const char *tid, const char *ver, int *n) {
    return game_entries(tid, ver, n, NULL);
}

/* A package label supplied by the owner is separate from the version the
   patch system actually reads. Do not change the lookup key or the hash. */
static const char *game_edition_note(const char *tid, const char *version) {
    if (!strcmp(tid, ZH_NIER) && (!strcmp(version, "01.00") || !strcmp(version, "1.00")))
        return "港版整合包标注 1.04，系统显示 1.00。需核对港版 1.04 游戏程序。";
    if (!strcmp(tid, ZH_BLOODBORNE) && (!strcmp(version, "01.10") || !strcmp(version, "1.10")))
        return "1.10 实验选项沿用 1.09 配置，实际分辨率和 MOD 兼容性待验证。";
    return NULL;
}

static void games_free(game_t *g, int n) {
    for (int i = 0; i < n; i++) free(g[i].patches);
    free(g);
}

static int game_cmp(const void *a, const void *b) {
    const game_t *x = a, *y = b;
    if (!!x->issue != !!y->issue) return x->issue ? 1 : -1;
    if (!!x->supported[0] != !!y->supported[0]) return x->supported[0] ? -1 : 1;
    int c = strcasecmp(x->name, y->name);
    return c ? c : strcmp(x->tid, y->tid);
}

/* Keep unmatched installations visible for diagnosis, without offering
   switches for entries of another game version. */
static game_t *games_scan(int *count) {
    *count = 0;
    int cap = 32, n = 0;
    game_t *g = malloc(sizeof(game_t) * (size_t)cap);
    if (!g) return NULL;
    const char *const *roots[] = { meta_dirs, app_dirs, patch_dirs };
    for (size_t root = 0; root < sizeof roots / sizeof roots[0]; root++) {
        for (int di = 0; roots[root][di]; di++) {
            DIR *d = opendir(roots[root][di]);
            if (!d) continue;
            struct dirent *e;
            while ((e = readdir(d))) {
                if (!game_tid(e->d_name)) continue;
                int i = 0;
                while (i < n && strcmp(g[i].tid, e->d_name)) i++;
                if (i < n) continue;
                if (n == cap) {
                    game_t *bigger = realloc(g, sizeof(game_t) * (size_t)cap * 2);
                    if (!bigger) { closedir(d); games_free(g, n); return NULL; }
                    g = bigger;
                    cap *= 2;
                }
                game_t *x = &g[n++];
                *x = (game_t){0};
                snprintf(x->tid, sizeof x->tid, "%.9s", e->d_name);
                game_versions(x);
                x->patches = game_entries(x->tid, x->version, &x->count, x);
            }
            closedir(d);
        }
    }
    qsort(g, (size_t)n, sizeof(game_t), game_cmp);
    *count = n;
    return g;
}

static char *settings_read(size_t *len) {
    char *s = ps_read(SETTINGS_XML, PS_MAX_FILE, len);
    if (!s) { s = calloc(1, 1); *len = 0; }
    return s;
}

/* What a launch of this title needs, from its enabled patches: bit 0 Pro mode, bit 1 8 GiB, bit 2 120 Hz output. */
enum { NEEDS_PRO = 1, NEEDS_8GIB = 2, NEEDS_120HZ = 4 };
static int game_needs(const char *tid) {
    char name[128], ver[16];
    if (!game_tid(tid)) return 0;
    int tracked = !strcmp(tid, ZH_BLOODBORNE) || !strcmp(tid, ZH_NIER);
    if (game_info(tid, name, sizeof name, ver, sizeof ver)) {
        if (tracked) log_line("edition: %s version unavailable", tid);
        return 0;
    }
    int n, needs = 0; size_t sl;
    gp_patch *p = game_patches(tid, ver, &n);
    char *s = settings_read(&sl);
    int available = 0, selected = 0;
    for (int i = 0; i < n; i++) {
        available += p[i].resolution;
        if (gp_setting(s, sl, p[i].hash) != 1) continue;
        if (tracked) log_line("edition: %s version=%s selected=%s hash=%s", tid, ver, p[i].name, p[i].hash);
        selected += p[i].resolution;
        needs |= (p[i].needs_pro ? NEEDS_PRO : 0) | (p[i].needs_8gib ? NEEDS_8GIB | NEEDS_PRO : 0) | (p[i].needs_120hz ? NEEDS_120HZ : 0);
    }
    if (tracked) {
        const char *note = game_edition_note(tid, ver);
        log_line("edition: %s version=%s resolution_options=%d selected=%d %s",
                 tid, ver, available, selected, note ? note : "");
    }
    free(p); free(s);
    return needs;
}

/* Sets one entry in a settings text being edited; logs why. Returns gp_setting_set's result. */
static int game_flip(char **out, size_t *ol, const char *tid, const gp_patch *p, int on, const char *why) {
    char *next; size_t next_len;
    if (gp_setting_set(*out, *ol, p->hash, on, &next, &next_len)) return -1;
    free(*out); *out = next; *ol = next_len;
    log_line("patches: %s: %s %s (%s)", tid, p->name, on ? "enabled" : "disabled", why);
    return 0;
}

/* Use the final checkbox state, including frame rate and resolution exclusions.
   If the XML write fails, restore a whitelist change made for this edit. */
static int game_save_settings(const char *tid, const gp_patch *patches, int count,
                              const char *xml, size_t len, char *msg, size_t cap) {
    int has_120hz = 0, enabled = 0;
    for (int i = 0; i < count; i++) {
        if (!patches[i].needs_120hz) continue;
        has_120hz = 1;
        if (gp_setting(xml, len, patches[i].hash) == 1) enabled = 1;
    }
    int changed = has_120hz ? hz120_sync(tid, enabled) : 0;
    if (changed < 0) {
        snprintf(msg, cap, "%s 的 120 Hz 白名单保存失败", tid);
        return -1;
    }
    if (!ps_write(PS_DIR, "!_settings.xml", xml, len)) return 0;
    if (changed && hz120_sync(tid, !enabled) < 0)
        snprintf(msg, cap, "补丁保存失败，请在中文补丁管理器检查 %s 的 120 Hz 开关", tid);
    else snprintf(msg, cap, "补丁设置保存失败");
    return -1;
}

/* Enables or disables one patch of a game. Enabling a frame rate entry (fps) disables the other frame rate entries of the same AppElf. Enabling a NeoEnabler resolution entry disables the other NeoEnabler
   resolution entries of that game for the same AppElf, so at most one is on per executable (a collection gets one per
   game it contains); other patches are not affected. In a collection the title ID starts in eboot.bin, which sets
   PS4 Pro mode: enabling a resolution of another executable also enables the eboot.bin resolution with the same 8 GiB
   need and resolution (gp_same_resolution; the first one listed when none matches) when no eboot.bin resolution is on,
   or when the entry needs 8 GiB and the eboot.bin one does not (it is replaced), and disabling the last eboot.bin
   resolution also disables the resolutions of the other executables. Refuses hashes that are not an entry of the
   game's installed version, and 8 GiB patches when 8 GiB is unavailable (unsupported firmware or no hypervisor
   exploit). Returns 0, or -1 with a reason in msg. */
static int game_set_patch(const char *tid, const char *hash, int on, int memory_ok, char *msg, size_t cap) {
    char name[128], ver[16];
    if (!game_tid(tid) || game_info(tid, name, sizeof name, ver, sizeof ver)) { snprintf(msg, cap, "Unknown game"); return -1; }
    int n; gp_patch *p = game_patches(tid, ver, &n), *hit = NULL;
    for (int i = 0; i < n; i++) if (!strcmp(p[i].hash, hash)) hit = &p[i];
    if (!hit) { free(p); snprintf(msg, cap, "This patch is not available for %s %s", tid, ver); return -1; }
    if (on && hit->needs_8gib && !memory_ok) { free(p); snprintf(msg, cap, "This patch needs 8GB Mode: firmware 13.20 or 13.60 (10.01, 12.02, 12.20, 12.70 and 13.00 experimental) with the validated no-HV launch hook installed"); return -1; }
    size_t sl, ol; char *s = settings_read(&sl), *out = NULL;
    int rc = gp_setting_set(s, sl, hash, on, &out, &ol), others = 0, fps_off = 0, k = (int)(hit - p), main_i = gp_main_entry(p, n, k);
    char extra[640] = "";
    for (int i = 0; !rc && on && hit->resolution && i < n; i++) {
        if (&p[i] == hit || !p[i].resolution || strcasecmp(p[i].elf, hit->elf) || gp_setting(out, ol, p[i].hash) != 1) continue;
        rc = game_flip(&out, &ol, tid, &p[i], 0, "one resolution per executable");
        others++;
    }
    for (int i = 0; !rc && on && hit->fps && i < n; i++) {
        if (&p[i] == hit || !p[i].fps || strcasecmp(p[i].elf, hit->elf) || gp_setting(out, ol, p[i].hash) != 1) continue;
        rc = game_flip(&out, &ol, tid, &p[i], 0, "one frame rate entry per executable");
        fps_off++;
    }
    int main_on = 0, main_8gib = 0;
    for (int i = 0; i < n; i++)
        if (p[i].resolution && gp_main_elf(&p[i]) && gp_setting(out, ol, p[i].hash) == 1) { main_on = 1; main_8gib |= p[i].needs_8gib; }
    /* the other executables start through LoadExec with the budget of the eboot.bin launch: an 8 GiB entry of one of
       them replaces an eboot.bin resolution that does not need 8 GiB by one that does */
    int upgrade = on && main_i >= 0 && main_on && hit->needs_8gib && !main_8gib;
    if (!rc && on && main_i >= 0 && (!main_on || upgrade)) {
        /* the eboot.bin resolution with the same 8 GiB need, then the same name, else the first one listed; never an
           8 GiB one without 8 GiB, and only an 8 GiB one for an upgrade */
        int pick = -1, best = -1;
        for (int i = 0; i < n; i++) {
            if (!p[i].resolution || !gp_main_elf(&p[i]) || (p[i].needs_8gib && !memory_ok) || (upgrade && !p[i].needs_8gib)) continue;
            int score = 2 * (!p[i].needs_8gib == !hit->needs_8gib) + gp_same_resolution(p[i].name, hit->name);
            if (score > best) { best = score; pick = i; }
        }
        if (pick < 0) rc = upgrade ? 0 : -2;
        else {
            for (int i = 0; !rc && upgrade && i < n; i++)
                if (i != pick && p[i].resolution && gp_main_elf(&p[i]) && gp_setting(out, ol, p[i].hash) == 1)
                    rc = game_flip(&out, &ol, tid, &p[i], 0, "replaced by an 8GB Mode eboot.bin resolution");
            if (!rc && !(rc = game_flip(&out, &ol, tid, &p[pick], 1, upgrade ? "8GB Mode is set when eboot.bin starts" : "the collection starts in eboot.bin"))) {
                if (upgrade) snprintf(extra, sizeof extra, ". %s needs 8GB Mode from the start of the collection, so %s was enabled instead",
                                      hit->title, p[pick].name);
                else snprintf(extra, sizeof extra, ". A PS4 Pro patch for %s is required for %s, so %s was enabled too",
                              p[pick].title, hit->title, p[pick].name);
            }
        }
    }
    if (!rc && !on && hit->resolution && gp_main_elf(hit) && !main_on) {
        int dropped = 0;
        for (int i = 0; !rc && i < n; i++) {
            if (gp_main_entry(p, n, i) < 0 || gp_setting(out, ol, p[i].hash) != 1) continue;
            if ((rc = game_flip(&out, &ol, tid, &p[i], 0, "no eboot.bin resolution is on"))) break;
            int seen = 0;               /* each game once: "... is required for <game> and <game>" */
            for (int j = 0; j < i && !seen; j++)
                seen = gp_main_entry(p, n, j) >= 0 && !strcmp(p[j].title, p[i].title) && gp_setting(s, sl, p[j].hash) == 1;
            if (seen) continue;
            size_t at = strlen(extra);
            if (!dropped++) snprintf(extra + at, sizeof extra - at, ". A PS4 Pro patch for %s is required for %s",
                                     hit->title, p[i].title);
            else snprintf(extra + at, sizeof extra - at, " and %s", p[i].title);
        }
    }
    if (rc == -2) snprintf(msg, cap, "%s: %s not enabled. A PS4 Pro patch for %s is required for %s, and none can be enabled",
                           tid, hit->name, p[main_i].title, hit->title);
    else if (rc) snprintf(msg, cap, "The patch system settings file is malformed; nothing changed");
    else if (game_save_settings(tid, p, n, out, ol, msg, cap)) rc = -1;
    else snprintf(msg, cap, "%s: %s %s%s%s", tid, hit->name, on ? "enabled" : "disabled",
                  others ? "; the other resolution was disabled" : fps_off ? "; the other frame rate entry was disabled" : "", extra);
    log_line("patches: %s", msg);
    free(out); free(s); free(p);
    return rc ? -1 : 0;
}

/* Turns off the enabled patches that need 8 GiB, of one game or, with only_tid NULL, of every game. For use while 8 GiB
   is not available: such a patch would run the game in Pro mode with the original memory. `why` goes to the log.
   Returns how many were turned off. */
static int games_drop_8gib(const char *only_tid, const char *why) {
    int n, dropped = 0; game_t *g = games_scan(&n);
    size_t sl; char *settings = settings_read(&sl);
    for (int i = 0; i < n; i++) {
        if (only_tid && strcmp(g[i].tid, only_tid)) continue;
        for (int k = 0; k < g[i].count; k++) {
            const gp_patch *p = &g[i].patches[k];
            char msg[2048];
            if (!p->needs_8gib || !settings || gp_setting(settings, sl, p->hash) != 1) continue;
            if (!game_set_patch(g[i].tid, p->hash, 0, 0, msg, sizeof msg)) {
                dropped++;
                log_line("patches: %s: \"%s\" turned off, it needs 8GB Mode (%s)", g[i].tid, p->name, why);
            }
        }
    }
    free(settings); games_free(g, n);
    return dropped;
}
