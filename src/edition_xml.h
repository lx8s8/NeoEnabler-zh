/* GPL-3.0-only. Explicit local editions in the Chinese patch library.
   Keep the source entries intact. Matching and hashes use the installed
   version, including the spelling returned by the console. */
#pragma once
#include "game_patches.h"

#define ZH_BLOODBORNE "CUSA03023"
#define ZH_NIER "CUSA06592"
#define NIER_REPO_FILE "NieRAutomata_CUSA04480.xml"

typedef struct {
    const char *file, *title, *source, *versions, *label;
} edition_rule;

static const edition_rule editions[] = {
    { ZH_BLOODBORNE ".xml", "Bloodborne", "01.09", "01.10,1.10", "【1.10 实验 · 沿用 1.09】" },
    { ZH_NIER ".xml", "NieR:Automata", "01.04", "01.00,1.00", "【1.04 整合版 · 系统 1.00】" }
};

static const edition_rule *edition_for(const char *file) {
    for (size_t i = 0; i < sizeof editions / sizeof editions[0]; i++)
        if (!strcmp(file, editions[i].file)) return &editions[i];
    return NULL;
}

static int edition_resolution(const xm_block *b, const edition_rule *rule) {
    return b->name_len && b->requires_len &&
           xm_same(b->title, b->title_len, rule->title, strlen(rule->title)) &&
           xm_same(b->elf, b->elf_len, "eboot.bin", 9) &&
           (xm_same(b->requires, b->requires_len, "pro", 3) ||
            xm_same(b->requires, b->requires_len, "pro,8gib", 8));
}

static int edition_target(const xm_block *b, const edition_rule *rule) {
    if (!b->ver_len) return 0;
    const char *alias = strchr(rule->versions, ',');
    const char *end = b->ver + b->ver_len;
    for (const char *v = b->ver; v < end;) {
        const char *comma = memchr(v, ',', (size_t)(end - v));
        const char *stop = comma ? comma : end;
        while (v < stop && isspace((unsigned char)*v)) v++;
        while (stop > v && isspace((unsigned char)stop[-1])) stop--;
        size_t n = (size_t)(stop - v);
        if (xm_same(v, n, rule->versions, (size_t)(alias - rule->versions)) ||
            xm_same(v, n, alias + 1, strlen(alias + 1))) return 1;
        if (!comma) break;
        v = comma + 1;
    }
    return 0;
}

/* Only use the designated source. In particular, 01.06/01.07 of NieR
   have different layouts and cannot stand in for a 01.04 installation. */
static int edition_xml(const char *file, const char *xml, size_t len, char **out, size_t *out_len) {
    *out = NULL;
    *out_len = len;
    const edition_rule *rule = edition_for(file);
    if (!rule) return 0;
    const char *close = xm_find(xml, len, "</Patch>");
    if (!close) return -1;
    xm_block b;
    int count = 0;
    size_t extra = 0;
    for (size_t pos = 0; xm_next(xml, len, pos, &b); pos = b.end) {
        if (!edition_resolution(&b, rule)) continue;
        if (edition_target(&b, rule)) return 0;
        if (!xm_same(b.ver, b.ver_len, rule->source, strlen(rule->source))) continue;
        extra += b.end - b.start + strlen(rule->label) + strlen(rule->versions) - b.ver_len + 3;
        count++;
    }
    if (!count) return 0;
    char *buf = malloc(len + extra + 1);
    if (!buf) return -1;
    size_t used = (size_t)(close - xml);
    memcpy(buf, xml, used);
    for (size_t pos = 0; xm_next(xml, len, pos, &b); pos = b.end) {
        if (!edition_resolution(&b, rule) || !xm_same(b.ver, b.ver_len, rule->source, strlen(rule->source))) continue;
        /* Substitute the two attribute values in document order. PatchList is copied verbatim. */
        int name_first = b.name < b.ver;
        const char *first = name_first ? b.name : b.ver;
        const char *second = name_first ? b.ver : b.name;
        const char *middle = first + (name_first ? 0 : b.ver_len);
        const char *last = second + (name_first ? b.ver_len : 0);
        int written = snprintf(buf + used, len + extra + 1 - used, "  %.*s%s%.*s%s%.*s\n",
            (int)(first - (xml + b.start)), xml + b.start, name_first ? rule->label : rule->versions,
            (int)(second - middle), middle, name_first ? rule->versions : rule->label,
            (int)((xml + b.end) - last), last);
        if (written < 0 || (size_t)written > len + extra - used) { free(buf); return -1; }
        used += (size_t)written;
    }
    size_t tail = len - (size_t)(close - xml);
    if (used + tail != len + extra) { free(buf); return -1; }
    memcpy(buf + used, close, tail);
    buf[used + tail] = 0;
    *out = buf;
    *out_len = used + tail;
    return count;
}
