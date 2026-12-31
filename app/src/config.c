#include "config.h"
#include <libxml/parser.h>
#include <libxml/tree.h>
#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <stddef.h>

typedef struct {
    const char *name;
    uint32_t min;
    uint32_t max;
    size_t offset;
} Field;

#define FIELD(n, lo, hi) { #n, lo, hi, offsetof(Config, n) }

static const Field timer_fields[] = {
    FIELD(focus_s, 1, 86400),
    FIELD(break_s, 1, 86400)
};
static const Field button_fields[] = {
    FIELD(debounce_ms, 1, 1000),
    FIELD(reset_ms, 2, 60000)
};
static const Field buzzer_fields[] = {
    FIELD(short_ms, 1, 10000),
    FIELD(long_ms, 1, 10000),
    FIELD(gap_ms, 1, 10000)
};
static const Field led_fields[] = {
    FIELD(min_duty_pct, 1, 100),
    FIELD(update_ms, 1, 10000),
    FIELD(pause_blink_ms, 1, 10000)
};

typedef struct {
    const char *name;
    const Field *fields;
    size_t count;
} Group;

#define GROUP(n) { #n, n##_fields, sizeof n##_fields / sizeof n##_fields[0] }
static const Group groups[] = {
    GROUP(timer), GROUP(button), GROUP(buzzer), GROUP(led)
};

static bool same_name(const xmlChar *a, const char *b)
{
    return xmlStrEqual(a, BAD_CAST b) != 0;
}

static bool parse_uint(const xmlChar *s, uint32_t min, uint32_t max,
                       uint32_t *result)
{
    if (!s || !*s)
        return false;
    uint32_t n = 0;
    for (; *s; ++s) {
        if (*s < '0' || *s > '9')
            return false;
        const uint32_t digit = (uint32_t)(*s - '0');
        if (n > (UINT32_MAX - digit) / 10u)
            return false;
        n = n * 10u + digit;
    }
    if (n < min || n > max)
        return false;
    *result = n;
    return true;
}

/* Permit whitespace and comments, not nested elements or arbitrary text. */
static bool empty_content(const xmlNode *node)
{
    for (const xmlNode *child = node->children; child; child = child->next) {
        if (child->type == XML_COMMENT_NODE)
            continue;
        if (child->type == XML_TEXT_NODE && xmlIsBlankNode(child))
            continue;
        return false;
    }
    return true;
}

static bool read_group(xmlNode *node, const Group *group, Config *temp)
{
    if (node->ns || node->nsDef || !empty_content(node)) {
        fprintf(stderr, "Config: invalid content in <%s>\n", group->name);
        return false;
    }

    for (const xmlAttr *a = node->properties; a; a = a->next) {
        bool known = false;
        for (size_t i = 0; i < group->count; ++i) {
            if (!a->ns && same_name(a->name, group->fields[i].name))
                known = true;
        }
        if (!known) {
            fprintf(stderr, "Config: unknown attribute in <%s>\n", group->name);
            return false;
        }
    }

    for (size_t i = 0; i < group->count; ++i) {
        const Field *f = &group->fields[i];
        xmlChar *raw = xmlGetProp(node, BAD_CAST f->name);
        uint32_t number = 0;
        bool ok = parse_uint(raw, f->min, f->max, &number);
        xmlFree(raw);
        if (!ok) {
            fprintf(stderr,
                    "Config: %s.%s must be an integer in [%" PRIu32 ", %" PRIu32 "]\n",
                    group->name, f->name, f->min, f->max);
            return false;
        }
        uint32_t *target = (uint32_t *)((unsigned char *)temp + f->offset);
        *target = number;
    }
    return true;
}

bool config_load(const char *path, Config *cfg)
{
    if (!path || !cfg)
        return false;
    /* Do not enable entity substitution, external DTD loading or network access. */
    xmlDoc *doc = xmlReadFile(path, NULL, XML_PARSE_NONET |
                             XML_PARSE_NOERROR | XML_PARSE_NOWARNING);
    if (!doc) {
        fprintf(stderr, "Config: cannot read or parse %s\n", path);
        return false;
    }

    bool ok = false;
    Config temp = {0};
    bool seen[sizeof groups / sizeof groups[0]] = {0};
    xmlNode *root = xmlDocGetRootElement(doc);
    /* Our format does not use DTDs, entities or namespaces. */
    if (doc->intSubset || doc->extSubset || !root ||
        !same_name(root->name, "focuslight") || root->ns ||
        root->nsDef || root->properties) {
        fprintf(stderr, "Config: expected plain <focuslight> root without DTD\n");
        goto done;
    }

    for (xmlNode *node = root->children; node; node = node->next) {
        if (node->type == XML_COMMENT_NODE ||
            (node->type == XML_TEXT_NODE && xmlIsBlankNode(node)))
            continue;
        if (node->type != XML_ELEMENT_NODE) {
            fprintf(stderr, "Config: unexpected text or XML node\n");
            goto done;
        }
        size_t i = 0;
        while (i < sizeof groups / sizeof groups[0] &&
               !same_name(node->name, groups[i].name))
            ++i;
        if (i == sizeof groups / sizeof groups[0] || seen[i]) {
            fprintf(stderr, "Config: unknown or repeated element\n");
            goto done;
        }
        if (!read_group(node, &groups[i], &temp))
            goto done;
        seen[i] = true;
    }
    for (size_t i = 0; i < sizeof groups / sizeof groups[0]; ++i) {
        if (!seen[i]) {
            fprintf(stderr, "Config: missing <%s>\n", groups[i].name);
            goto done;
        }
    }
    if (temp.reset_ms <= temp.debounce_ms || temp.long_ms <= temp.short_ms) {
        fprintf(stderr, "Config: reset_ms must exceed debounce_ms; long_ms must exceed short_ms\n");
        goto done;
    }

    *cfg = temp;
    ok = true;
done:
    xmlFreeDoc(doc);
    return ok;
}
