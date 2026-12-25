#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "flycast_cfg.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void copy_str(char *dst, size_t dst_sz, const char *src) {
    if (!dst || dst_sz == 0) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t n = strlen(src);
    if (n >= dst_sz) {
        n = dst_sz - 1;
    }
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static int ci_starts_with(const char *s, const char *prefix) {
    while (*prefix) {
        if (tolower((unsigned char)*s) != tolower((unsigned char)*prefix)) {
            return 0;
        }
        s++;
        prefix++;
    }
    return 1;
}

const char *flycast_ui_lang_from_env(const char *gizlet_lang) {
    if (!gizlet_lang || !gizlet_lang[0]) {
        return "en";
    }
    if (ci_starts_with(gizlet_lang, "zh_hk") ||
        ci_starts_with(gizlet_lang, "zh-hk") ||
        ci_starts_with(gizlet_lang, "zh_mo") ||
        ci_starts_with(gizlet_lang, "zh-mo")) {
        return "zh_HK";
    }
    if (ci_starts_with(gizlet_lang, "zh_tw") ||
        ci_starts_with(gizlet_lang, "zh-tw") ||
        ci_starts_with(gizlet_lang, "zh-hant") ||
        ci_starts_with(gizlet_lang, "zh_hant")) {
        return "zh_TW";
    }
    if (ci_starts_with(gizlet_lang, "zh")) {
        return "zh_CN";
    }
    if (ci_starts_with(gizlet_lang, "ja")) {
        return "ja";
    }
    if (ci_starts_with(gizlet_lang, "ko")) {
        return "ko";
    }
    if (ci_starts_with(gizlet_lang, "fr")) {
        return "fr";
    }
    if (ci_starts_with(gizlet_lang, "hu")) {
        return "hu";
    }
    if (ci_starts_with(gizlet_lang, "pt_br") || ci_starts_with(gizlet_lang, "pt-br")) {
        return "pt_BR";
    }
    if (ci_starts_with(gizlet_lang, "sv")) {
        return "sv";
    }
    return "en";
}

struct btn_entry {
    const char *name;
    int code;
};

/*
 * r36s_Gamepad SDL joystick button indices (matching Gizlet OS kernel driver
 * and runtime-pm/runtime-retroarch). "guide" (b10 / Fn) is intentionally
 * omitted so Gizlet OS always owns Fn.
 */
static const struct btn_entry k_r36s_gamepad_table[] = {
    {"south", 0},
    {"east", 1},
    {"north", 2},
    {"west", 3},
    {"left_shoulder", 4},
    {"right_shoulder", 5},
    {"left_trigger", 6},
    {"right_trigger", 7},
    {"back", 8},
    {"start", 9},
    {"left_stick", 11},
    {"right_stick", 12},
    {"dpad_up", 13},
    {"dpad_down", 14},
    {"dpad_left", 15},
    {"dpad_right", 16},
};

/*
 * W3C KeyboardEvent.code -> SDL2 SDL_Scancode (USB HID Usage Page 0x07).
 * Flycast SDLKeyboardDevice stores SDL_Scancode integers directly.
 */
static const struct btn_entry k_sdl_scancode_table[] = {
    {"KeyA", 4}, {"KeyB", 5}, {"KeyC", 6}, {"KeyD", 7},
    {"KeyE", 8}, {"KeyF", 9}, {"KeyG", 10}, {"KeyH", 11},
    {"KeyI", 12}, {"KeyJ", 13}, {"KeyK", 14}, {"KeyL", 15},
    {"KeyM", 16}, {"KeyN", 17}, {"KeyO", 18}, {"KeyP", 19},
    {"KeyQ", 20}, {"KeyR", 21}, {"KeyS", 22}, {"KeyT", 23},
    {"KeyU", 24}, {"KeyV", 25}, {"KeyW", 26}, {"KeyX", 27},
    {"KeyY", 28}, {"KeyZ", 29},
    {"Digit1", 30}, {"Digit2", 31}, {"Digit3", 32}, {"Digit4", 33},
    {"Digit5", 34}, {"Digit6", 35}, {"Digit7", 36}, {"Digit8", 37},
    {"Digit9", 38}, {"Digit0", 39},
    {"Enter", 40}, {"Escape", 41}, {"Backspace", 42}, {"Tab", 43}, {"Space", 44},
    {"Minus", 45}, {"Equal", 46}, {"BracketLeft", 47}, {"BracketRight", 48},
    {"Backslash", 49}, {"Semicolon", 51}, {"Quote", 52}, {"Backquote", 53},
    {"Comma", 54}, {"Period", 55}, {"Slash", 56}, {"CapsLock", 57},
    {"F1", 58}, {"F2", 59}, {"F3", 60}, {"F4", 61},
    {"F5", 62}, {"F6", 63}, {"F7", 64}, {"F8", 65},
    {"F9", 66}, {"F10", 67}, {"F11", 68}, {"F12", 69},
    {"Pause", 72}, {"Insert", 73}, {"Home", 74}, {"PageUp", 75},
    {"Delete", 76}, {"End", 77}, {"PageDown", 78},
    {"ArrowRight", 79}, {"ArrowLeft", 80}, {"ArrowDown", 81}, {"ArrowUp", 82},
    {"NumpadDivide", 84}, {"NumpadMultiply", 85}, {"NumpadSubtract", 86},
    {"NumpadAdd", 87}, {"NumpadEnter", 88},
    {"Numpad1", 89}, {"Numpad2", 90}, {"Numpad3", 91}, {"Numpad4", 92},
    {"Numpad5", 93}, {"Numpad6", 94}, {"Numpad7", 95}, {"Numpad8", 96},
    {"Numpad9", 97}, {"Numpad0", 98}, {"NumpadDecimal", 99},
    {"ContextMenu", 101}, {"NumpadEqual", 103},
    {"ControlLeft", 224}, {"ShiftLeft", 225}, {"AltLeft", 226}, {"MetaLeft", 227},
    {"ControlRight", 228}, {"ShiftRight", 229}, {"AltRight", 230}, {"MetaRight", 231},
};

int flycast_r36s_gamepad_btn(const char *pos) {
    if (!pos || !pos[0]) {
        return -1;
    }
    for (size_t i = 0; i < sizeof(k_r36s_gamepad_table) / sizeof(k_r36s_gamepad_table[0]); i++) {
        if (strcmp(pos, k_r36s_gamepad_table[i].name) == 0) {
            return k_r36s_gamepad_table[i].code;
        }
    }
    return -1;
}

int flycast_sdl_scancode(const char *w3c_code) {
    if (!w3c_code || !w3c_code[0]) {
        return -1;
    }
    for (size_t i = 0; i < sizeof(k_sdl_scancode_table) / sizeof(k_sdl_scancode_table[0]); i++) {
        if (strcmp(w3c_code, k_sdl_scancode_table[i].name) == 0) {
            return k_sdl_scancode_table[i].code;
        }
    }
    return -1;
}

static const char *const k_gamepad_var_suffixes[GIZLET_BTN_COUNT] = {
    "UP", "DOWN", "LEFT", "RIGHT",
    "A", "B", "X", "Y",
    "L1", "R1", "L2", "R2",
    "SELECT", "START", "L3", "R3",
};

static const char *const k_gamepad_defaults[GIZLET_BTN_COUNT] = {
    "dpad_up", "dpad_down", "dpad_left", "dpad_right",
    "east", "south", "north", "west",
    "left_shoulder", "right_shoulder", "left_trigger", "right_trigger",
    "back", "start", "left_stick", "right_stick",
};

static const char *const k_keyboard_var_suffixes[GIZLET_KB_COUNT] = {
    "UP", "DOWN", "LEFT", "RIGHT",
    "A", "B", "X", "Y",
    "L1", "R1", "L2", "R2",
    "SELECT", "START", "L3", "R3",
    "LEFT_STICK_UP", "LEFT_STICK_DOWN", "LEFT_STICK_LEFT", "LEFT_STICK_RIGHT",
    "RIGHT_STICK_UP", "RIGHT_STICK_DOWN", "RIGHT_STICK_LEFT", "RIGHT_STICK_RIGHT",
};

static const char *const k_keyboard_defaults[GIZLET_KB_COUNT] = {
    "ArrowUp,KeyW", "ArrowDown,KeyS", "ArrowLeft,KeyA", "ArrowRight,KeyD",
    "Space,Enter,KeyK", "Backspace,KeyJ", "KeyI", "KeyU",
    "KeyQ", "KeyE", "KeyZ", "KeyC",
    "KeyO", "KeyP", "", "",
    "", "", "", "",
    "KeyR", "KeyF", "", "",
};

static int parse_deadzone_pct(const char *raw) {
    if (!raw || !raw[0]) {
        return 20;
    }
    int saw_digit = 0;
    int saw_dot = 0;
    for (const char *p = raw; *p; p++) {
        if (isdigit((unsigned char)*p)) {
            saw_digit = 1;
        } else if (*p == '.' && !saw_dot) {
            saw_dot = 1;
        } else {
            return 20;
        }
    }
    if (!saw_digit) {
        return 20;
    }
    char *end = NULL;
    double v = strtod(raw, &end);
    if (end == raw || *end != '\0' || v < 0.0 || v > 0.9) {
        return 20;
    }
    int pct = (int)(v * 100.0 + 0.5);
    if (pct < 0) pct = 0;
    if (pct > 90) pct = 90;
    return pct;
}

static void trim_ws(char *s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r' || s[len - 1] == ' ' || s[len - 1] == '\t')) {
        s[--len] = '\0';
    }
    size_t start = 0;
    while (s[start] == ' ' || s[start] == '\t') {
        start++;
    }
    if (start > 0) {
        memmove(s, s + start, len - start + 1);
    }
}

static void unquote_sh_value(const char *raw, char *out, size_t out_sz) {
    size_t len = strlen(raw);
    if (len >= 2 && raw[0] == '\'' && raw[len - 1] == '\'') {
        size_t j = 0;
        for (size_t i = 1; i + 1 < len && j + 1 < out_sz; i++) {
            if (raw[i] == '\'' && i + 4 <= len - 1 &&
                raw[i + 1] == '\\' && raw[i + 2] == '\'' && raw[i + 3] == '\'') {
                out[j++] = '\'';
                i += 3;
            } else {
                out[j++] = raw[i];
            }
        }
        out[j] = '\0';
        return;
    }
    if (len >= 2 && raw[0] == '"' && raw[len - 1] == '"') {
        size_t copy_len = len - 2;
        if (copy_len >= out_sz) {
            copy_len = out_sz - 1;
        }
        memcpy(out, raw + 1, copy_len);
        out[copy_len] = '\0';
        return;
    }
    copy_str(out, out_sz, raw);
}

void flycast_parse_input_sh(const char *sh_text, struct flycast_input_cfg *out) {
    memset(out, 0, sizeof(*out));
    out->deadzone_pct = 20;
    for (int i = 0; i < GIZLET_BTN_COUNT; i++) {
        copy_str(out->gamepad[i], FLYCAST_CFG_MAX_STR, k_gamepad_defaults[i]);
    }
    for (int i = 0; i < GIZLET_KB_COUNT; i++) {
        copy_str(out->keyboard[i], FLYCAST_CFG_MAX_STR, k_keyboard_defaults[i]);
    }
    if (!sh_text || !sh_text[0]) {
        return;
    }

    const char *p = sh_text;
    while (*p) {
        const char *nl = strchr(p, '\n');
        size_t line_len = nl ? (size_t)(nl - p) : strlen(p);
        while (line_len > 0 && (p[line_len - 1] == '\r' || p[line_len - 1] == ' ' || p[line_len - 1] == '\t')) {
            line_len--;
        }
        if (line_len > 0 && line_len < 2048) {
            char line[2048];
            memcpy(line, p, line_len);
            line[line_len] = '\0';
            char *eq = strchr(line, '=');
            if (eq) {
                *eq = '\0';
                const char *key = line;
                char val[FLYCAST_CFG_MAX_STR];
                unquote_sh_value(eq + 1, val, sizeof(val));

                if (strcmp(key, "GIZLET_SWAP_AB_RESOLVED") == 0) {
                    out->swap_ab = (strcmp(val, "1") == 0) ? 1 : 0;
                } else if (strcmp(key, "GIZLET_DEADZONE_LEFT") == 0) {
                    out->deadzone_pct = parse_deadzone_pct(val);
                } else if (strncmp(key, "GIZLET_GAMEPAD_", 15) == 0) {
                    const char *sfx = key + 15;
                    for (int i = 0; i < GIZLET_BTN_COUNT; i++) {
                        if (strcmp(sfx, k_gamepad_var_suffixes[i]) == 0) {
                            copy_str(out->gamepad[i], FLYCAST_CFG_MAX_STR, val);
                            break;
                        }
                    }
                } else if (strncmp(key, "GIZLET_KEYBOARD_", 16) == 0) {
                    const char *sfx = key + 16;
                    for (int i = 0; i < GIZLET_KB_COUNT; i++) {
                        if (strcmp(sfx, k_keyboard_var_suffixes[i]) == 0) {
                            copy_str(out->keyboard[i], FLYCAST_CFG_MAX_STR, val);
                            break;
                        }
                    }
                }
            }
        }
        if (!nl) {
            break;
        }
        p = nl + 1;
    }
}

static int first_code_from_csv(const char *csv, int (*lookup)(const char *)) {
    if (!csv || !csv[0]) {
        return -1;
    }
    char copy[FLYCAST_CFG_MAX_STR];
    copy_str(copy, sizeof(copy), csv);
    char *tok = copy;
    while (tok && *tok) {
        char *comma = strchr(tok, ',');
        if (comma) {
            *comma = '\0';
        }
        trim_ws(tok);
        int code = lookup(tok);
        if (code >= 0) {
            return code;
        }
        tok = comma ? (comma + 1) : NULL;
    }
    return -1;
}

static const char *vpad_sdl_token(const char *pos) {
    static const struct {
        const char *name;
        const char *token;
    } table[] = {
        {"south", "b0"},
        {"east", "b1"},
        {"north", "b2"},
        {"west", "b3"},
        {"left_shoulder", "b4"},
        {"right_shoulder", "b5"},
        {"left_trigger", "a2"},
        {"right_trigger", "a5"},
        {"back", "b6"},
        {"start", "b7"},
        {"left_stick", "b9"},
        {"right_stick", "b10"},
        {"dpad_up", "h0.1"},
        {"dpad_down", "h0.4"},
        {"dpad_left", "h0.8"},
        {"dpad_right", "h0.2"},
    };
    if (!pos || !pos[0]) {
        return NULL;
    }
    for (size_t i = 0; i < sizeof(table) / sizeof(table[0]); i++) {
        if (strcmp(pos, table[i].name) == 0) {
            return table[i].token;
        }
    }
    return NULL;
}

static const char *first_token_from_csv(const char *csv, const char *(*lookup)(const char *)) {
    if (!csv || !csv[0]) {
        return NULL;
    }
    char copy[FLYCAST_CFG_MAX_STR];
    copy_str(copy, sizeof(copy), csv);
    char *tok = copy;
    while (tok && *tok) {
        char *comma = strchr(tok, ',');
        if (comma) {
            *comma = '\0';
        }
        trim_ws(tok);
        const char *mapped = lookup(tok);
        if (mapped) {
            return mapped;
        }
        tok = comma ? (comma + 1) : NULL;
    }
    return NULL;
}

int flycast_build_sdl_gamecontrollerconfig(const struct flycast_input_cfg *cfg,
                                           char *out, size_t out_sz) {
    static const struct {
        const char *sdl_name;
        int btn_idx;
    } fields[] = {
        {"a", GIZLET_BTN_A},
        {"b", GIZLET_BTN_B},
        {"x", GIZLET_BTN_X},
        {"y", GIZLET_BTN_Y},
        {"leftshoulder", GIZLET_BTN_L1},
        {"rightshoulder", GIZLET_BTN_R1},
        {"lefttrigger", GIZLET_BTN_L2},
        {"righttrigger", GIZLET_BTN_R2},
        {"back", GIZLET_BTN_SELECT},
        {"start", GIZLET_BTN_START},
        {"leftstick", GIZLET_BTN_L3},
        {"rightstick", GIZLET_BTN_R3},
        {"dpup", GIZLET_BTN_UP},
        {"dpdown", GIZLET_BTN_DOWN},
        {"dpleft", GIZLET_BTN_LEFT},
        {"dpright", GIZLET_BTN_RIGHT},
    };
    static const char *const k_vpad_headers[2] = {
        "030081b85e0400008e02000010010000,Microsoft X-Box 360 pad,",
        "030000005e0400008e02000010010000,Microsoft X-Box 360 pad,",
    };

    if (!cfg || !out || out_sz < 128) {
        return -1;
    }
    size_t pos = 0;

    /* Emit canonical Gizlet OS Xbox 360 virtual gamepad entries (SDL2 2.24+ CRC16 & zero-CRC). */
    for (size_t h = 0; h < 2; h++) {
        int n = snprintf(out + pos, out_sz - pos, "%s", k_vpad_headers[h]);
        if (n < 0 || pos + (size_t)n >= out_sz) {
            return -1;
        }
        pos += (size_t)n;
        for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); i++) {
            const char *tok = first_token_from_csv(cfg->gamepad[fields[i].btn_idx], vpad_sdl_token);
            if (!tok) {
                continue;
            }
            int w = snprintf(out + pos, out_sz - pos, "%s:%s,", fields[i].sdl_name, tok);
            if (w < 0 || pos + (size_t)w >= out_sz) {
                return -1;
            }
            pos += (size_t)w;
        }
        int tail = snprintf(out + pos, out_sz - pos,
                            "guide:b8,leftx:a0,lefty:a1,rightx:a3,righty:a4,platform:Linux,\n");
        if (tail < 0 || pos + (size_t)tail >= out_sz) {
            return -1;
        }
        pos += (size_t)tail;
    }

    /* Legacy R36S hardware fallback for pre-inputd OS cards. */
    int n = snprintf(out + pos, out_sz - pos, "19000000010000008811000088010000,r36s_Gamepad,");
    if (n < 0 || pos + (size_t)n >= out_sz) {
        return -1;
    }
    pos += (size_t)n;
    for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); i++) {
        int code = first_code_from_csv(cfg->gamepad[fields[i].btn_idx], flycast_r36s_gamepad_btn);
        if (code < 0) {
            continue;
        }
        int w = snprintf(out + pos, out_sz - pos, "%s:b%d,", fields[i].sdl_name, code);
        if (w < 0 || pos + (size_t)w >= out_sz) {
            return -1;
        }
        pos += (size_t)w;
    }
    int tail = snprintf(out + pos, out_sz - pos,
                        "guide:b10,leftx:a0,lefty:a1,rightx:a2,righty:a3,platform:Linux,");
    if (tail < 0 || pos + (size_t)tail >= out_sz) {
        return -1;
    }
    return 0;
}

static int safe_open_dir_root(const char *path) {
    if (!path || !path[0]) {
        errno = EINVAL;
        return -1;
    }
    char clean[1024];
    size_t len = strlen(path);
    if (len >= sizeof(clean)) {
        errno = ENAMETOOLONG;
        return -1;
    }
    memcpy(clean, path, len + 1);
    while (len > 1 && clean[len - 1] == '/') {
        clean[--len] = '\0';
    }
    return open(clean, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
}

static int safe_mkdir_open_at(int parent_fd, const char *name) {
    if (!name || !name[0] || strchr(name, '/') != NULL ||
        strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        errno = EINVAL;
        return -1;
    }
    if (mkdirat(parent_fd, name, 0755) != 0 && errno != EEXIST) {
        return -1;
    }
    return openat(parent_fd, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
}

static int split_parent_leaf(const char *path, char *dir_out, size_t dir_sz,
                             const char **leaf_out) {
    if (!path || !path[0]) {
        errno = EINVAL;
        return -1;
    }
    const char *slash = strrchr(path, '/');
    if (!slash) {
        copy_str(dir_out, dir_sz, ".");
        *leaf_out = path;
        return 0;
    }
    if (slash[1] == '\0') {
        errno = EINVAL;
        return -1;
    }
    size_t dlen = (size_t)(slash - path);
    if (dlen == 0) {
        copy_str(dir_out, dir_sz, "/");
    } else {
        if (dlen >= dir_sz) {
            errno = ENAMETOOLONG;
            return -1;
        }
        memcpy(dir_out, path, dlen);
        dir_out[dlen] = '\0';
    }
    *leaf_out = slash + 1;
    return 0;
}

static FILE *safe_read_open_at(int dirfd, const char *filename, int *io_err) {
    *io_err = 0;
    int fd = openat(dirfd, filename, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) {
        if (errno == ENOENT) {
            return NULL;
        }
        *io_err = 1;
        return NULL;
    }
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) {
        close(fd);
        errno = ELOOP;
        *io_err = 1;
        return NULL;
    }
    FILE *in = fdopen(fd, "rb");
    if (!in) {
        close(fd);
        *io_err = 1;
        return NULL;
    }
    return in;
}

static int safe_create_tmp_at(int dirfd, const char *prefix,
                              char *tmp_name, size_t tmp_sz, FILE **out_file) {
    static unsigned counter = 0;
    for (unsigned attempt = 0; attempt < 64; attempt++) {
        unsigned seq = ++counter;
        int n = snprintf(tmp_name, tmp_sz, ".%s.tmp.%ld.%u", prefix, (long)getpid(), seq);
        if (n < 0 || (size_t)n >= tmp_sz) {
            errno = ENAMETOOLONG;
            return -1;
        }
        int fd = openat(dirfd, tmp_name,
                        O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC,
                        0644);
        if (fd >= 0) {
            FILE *f = fdopen(fd, "wb");
            if (!f) {
                int saved = errno;
                close(fd);
                unlinkat(dirfd, tmp_name, 0);
                errno = saved;
                return -1;
            }
            *out_file = f;
            return 0;
        }
        if (errno != EEXIST) {
            return -1;
        }
    }
    errno = EEXIST;
    return -1;
}

static int safe_finish_replace_at(int dirfd, const char *tmp_name,
                                  const char *target_name, FILE *out) {
    int failed = ferror(out) != 0;
    if (fflush(out) != 0) {
        failed = 1;
    }
    if (fclose(out) != 0) {
        failed = 1;
    }
    if (failed) {
        unlinkat(dirfd, tmp_name, 0);
        return -1;
    }
    struct stat st;
    if (fstatat(dirfd, target_name, &st, AT_SYMLINK_NOFOLLOW) == 0 && !S_ISREG(st.st_mode)) {
        unlinkat(dirfd, tmp_name, 0);
        errno = ELOOP;
        return -1;
    }
    if (renameat(dirfd, tmp_name, dirfd, target_name) != 0) {
        unlinkat(dirfd, tmp_name, 0);
        return -1;
    }
    return 0;
}

static int set_ini_key_at(int dirfd, const char *filename, const char *section,
                          const char *key, const char *value, int only_if_missing) {
    int open_err = 0;
    FILE *in = safe_read_open_at(dirfd, filename, &open_err);
    if (open_err) {
        return -1;
    }

    char **lines = NULL;
    size_t n_lines = 0;
    size_t cap_lines = 0;
    int rc = -1;

    if (in) {
        char buf[4096];
        while (fgets(buf, sizeof(buf), in)) {
            size_t l = strlen(buf);
            while (l > 0 && (buf[l - 1] == '\n' || buf[l - 1] == '\r')) {
                buf[--l] = '\0';
            }
            if (n_lines == cap_lines) {
                cap_lines = cap_lines ? cap_lines * 2 : 64;
                char **next = realloc(lines, cap_lines * sizeof(char *));
                if (!next) {
                    fclose(in);
                    goto cleanup;
                }
                lines = next;
            }
            lines[n_lines] = strdup(buf);
            if (!lines[n_lines]) {
                fclose(in);
                goto cleanup;
            }
            n_lines++;
        }
        int read_err = ferror(in) != 0;
        if (fclose(in) != 0 || read_err) {
            goto cleanup;
        }
    }

    int in_sec = 0;
    int found_sec = 0;
    int updated = 0;
    size_t insert_at = n_lines;
    size_t key_len = strlen(key);

    for (size_t i = 0; i < n_lines; i++) {
        char tmp[4096];
        copy_str(tmp, sizeof(tmp), lines[i]);
        trim_ws(tmp);
        if (tmp[0] == '[' && tmp[strlen(tmp) - 1] == ']') {
            if (in_sec && !updated) {
                insert_at = i;
            }
            tmp[strlen(tmp) - 1] = '\0';
            in_sec = (strcmp(tmp + 1, section) == 0);
            if (in_sec) {
                found_sec = 1;
                insert_at = i + 1;
            }
            continue;
        }
        if (in_sec) {
            if (tmp[0] != '\0' && tmp[0] != '#' && tmp[0] != ';') {
                insert_at = i + 1;
            }
            if (!updated && strncmp(tmp, key, key_len) == 0) {
                const char *after = tmp + key_len;
                while (*after == ' ' || *after == '\t') {
                    after++;
                }
                if (*after == '=') {
                    if (only_if_missing) {
                        rc = 0;
                        goto cleanup;
                    }
                    size_t needed = strlen(key) + strlen(value) + 8;
                    char *repl = malloc(needed);
                    if (!repl) {
                        goto cleanup;
                    }
                    snprintf(repl, needed, "%s = %s", key, value);
                    free(lines[i]);
                    lines[i] = repl;
                    updated = 1;
                }
            }
        }
    }

    char tmp_name[256];
    FILE *out = NULL;
    if (safe_create_tmp_at(dirfd, "flycast_ini", tmp_name, sizeof(tmp_name), &out) != 0) {
        goto cleanup;
    }

    int write_err = 0;
    for (size_t i = 0; !write_err && i <= n_lines; i++) {
        if (!updated && found_sec && i == insert_at) {
            if (fprintf(out, "%s = %s\n", key, value) < 0) {
                write_err = 1;
                break;
            }
            updated = 1;
        }
        if (i < n_lines) {
            if (fprintf(out, "%s\n", lines[i]) < 0) {
                write_err = 1;
                break;
            }
        }
    }
    if (!write_err && !found_sec) {
        if (n_lines > 0 && lines[n_lines - 1][0] != '\0') {
            if (fputc('\n', out) == EOF) {
                write_err = 1;
            }
        }
        if (!write_err && fprintf(out, "[%s]\n%s = %s\n", section, key, value) < 0) {
            write_err = 1;
        }
    }

    if (write_err) {
        fclose(out);
        unlinkat(dirfd, tmp_name, 0);
        goto cleanup;
    }
    rc = safe_finish_replace_at(dirfd, tmp_name, filename, out);

cleanup:
    for (size_t k = 0; k < n_lines; k++) {
        free(lines[k]);
    }
    free(lines);
    return rc;
}

int flycast_set_ini_key(const char *path, const char *section, const char *key,
                        const char *value, int only_if_missing) {
    char dir_path[1024];
    const char *leaf = NULL;
    if (split_parent_leaf(path, dir_path, sizeof(dir_path), &leaf) != 0) {
        return -1;
    }
    int dirfd = safe_open_dir_root(dir_path);
    if (dirfd < 0) {
        return -1;
    }
    int rc = set_ini_key_at(dirfd, leaf, section, key, value, only_if_missing);
    close(dirfd);
    return rc;
}

struct bind_list {
    int codes[64];
    const char *keys[64];
    size_t count;
};

static void bind_list_add_code(struct bind_list *bl, int code, const char *dc_key) {
    if (code < 0 || !dc_key || bl->count >= 64) {
        return;
    }
    for (size_t i = 0; i < bl->count; i++) {
        if (bl->codes[i] == code) {
            return;
        }
    }
    bl->codes[bl->count] = code;
    bl->keys[bl->count] = dc_key;
    bl->count++;
}

static void bind_list_add_csv(struct bind_list *bl, const char *csv,
                              int (*lookup)(const char *), const char *dc_key) {
    if (!csv || !csv[0]) {
        return;
    }
    char copy[FLYCAST_CFG_MAX_STR];
    copy_str(copy, sizeof(copy), csv);
    char *tok = copy;
    while (tok && *tok) {
        char *comma = strchr(tok, ',');
        if (comma) {
            *comma = '\0';
        }
        trim_ws(tok);
        int code = lookup(tok);
        if (code >= 0) {
            bind_list_add_code(bl, code, dc_key);
        }
        tok = comma ? (comma + 1) : NULL;
    }
}

static int write_r36s_mapping_at(int dirfd, const char *filename,
                                 const struct flycast_input_cfg *cfg, int arcade) {
    struct bind_list bl;
    memset(&bl, 0, sizeof(bl));

    bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_UP], flycast_r36s_gamepad_btn, "btn_dpad1_up");
    bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_DOWN], flycast_r36s_gamepad_btn, "btn_dpad1_down");
    bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_LEFT], flycast_r36s_gamepad_btn, "btn_dpad1_left");
    bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_RIGHT], flycast_r36s_gamepad_btn, "btn_dpad1_right");
    bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_START], flycast_r36s_gamepad_btn, "btn_start");

    if (arcade) {
        bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_A], flycast_r36s_gamepad_btn, "btn_a");
        bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_B], flycast_r36s_gamepad_btn, "btn_b");
        bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_X], flycast_r36s_gamepad_btn, "btn_c");
        bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_Y], flycast_r36s_gamepad_btn, "btn_x");
        bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_R1], flycast_r36s_gamepad_btn, "btn_y");
        bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_L1], flycast_r36s_gamepad_btn, "btn_z");
        bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_SELECT], flycast_r36s_gamepad_btn, "btn_d");
    } else {
        bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_A], flycast_r36s_gamepad_btn, "btn_a");
        bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_B], flycast_r36s_gamepad_btn, "btn_b");
        bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_X], flycast_r36s_gamepad_btn, "btn_x");
        bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_Y], flycast_r36s_gamepad_btn, "btn_y");
        bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_L1], flycast_r36s_gamepad_btn, "btn_trigger_left");
        bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_R1], flycast_r36s_gamepad_btn, "btn_trigger_right");
    }

    /* Fn (Guide / b10) belongs to Gizlet OS. L2 opens Flycast menu; R2 toggles fast-forward. */
    bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_L2], flycast_r36s_gamepad_btn, "btn_menu");
    bind_list_add_csv(&bl, cfg->gamepad[GIZLET_BTN_R2], flycast_r36s_gamepad_btn, "btn_fforward");

    char tmp_name[256];
    FILE *out = NULL;
    if (safe_create_tmp_at(dirfd, "r36s_map", tmp_name, sizeof(tmp_name), &out) != 0) {
        return -1;
    }

    int err = 0;
    if (fprintf(out,
                "[analog]\n"
                "bind0 = 0-:axis_left\n"
                "bind1 = 0+:axis_right\n"
                "bind2 = 1-:axis_up\n"
                "bind3 = 1+:axis_down\n"
                "bind4 = 2-:axis2_left\n"
                "bind5 = 2+:axis2_right\n"
                "bind6 = 3-:axis2_up\n"
                "bind7 = 3+:axis2_down\n"
                "\n[digital]\n") < 0) {
        err = 1;
    }
    for (size_t i = 0; !err && i < bl.count; i++) {
        if (fprintf(out, "bind%zu = %d:%s\n", i, bl.codes[i], bl.keys[i]) < 0) {
            err = 1;
        }
    }
    if (!err && fprintf(out,
                        "\n[emulator]\n"
                        "dead_zone = %d\n"
                        "mapping_name = r36s_Gamepad\n"
                        "rumble_power = 100\n"
                        "saturation = 100\n"
                        "version = 3\n",
                        cfg->deadzone_pct) < 0) {
        err = 1;
    }

    if (err) {
        fclose(out);
        unlinkat(dirfd, tmp_name, 0);
        return -1;
    }
    return safe_finish_replace_at(dirfd, tmp_name, filename, out);
}

static int write_keyboard_mapping_at(int dirfd, const char *filename,
                                     const struct flycast_input_cfg *cfg, int arcade) {
    struct bind_list bl;
    memset(&bl, 0, sizeof(bl));

    bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_UP], flycast_sdl_scancode, "btn_dpad1_up");
    bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_DOWN], flycast_sdl_scancode, "btn_dpad1_down");
    bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_LEFT], flycast_sdl_scancode, "btn_dpad1_left");
    bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_RIGHT], flycast_sdl_scancode, "btn_dpad1_right");
    bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_START], flycast_sdl_scancode, "btn_start");

    if (arcade) {
        bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_A], flycast_sdl_scancode, "btn_a");
        bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_B], flycast_sdl_scancode, "btn_b");
        bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_X], flycast_sdl_scancode, "btn_c");
        bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_Y], flycast_sdl_scancode, "btn_x");
        bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_R1], flycast_sdl_scancode, "btn_y");
        bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_L1], flycast_sdl_scancode, "btn_z");
        bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_SELECT], flycast_sdl_scancode, "btn_d");
    } else {
        bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_A], flycast_sdl_scancode, "btn_a");
        bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_B], flycast_sdl_scancode, "btn_b");
        bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_X], flycast_sdl_scancode, "btn_x");
        bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_Y], flycast_sdl_scancode, "btn_y");
        bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_L1], flycast_sdl_scancode, "btn_trigger_left");
        bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_R1], flycast_sdl_scancode, "btn_trigger_right");
    }

    bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_LSTICK_UP], flycast_sdl_scancode, "btn_analog_up");
    bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_LSTICK_DOWN], flycast_sdl_scancode, "btn_analog_down");
    bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_LSTICK_LEFT], flycast_sdl_scancode, "btn_analog_left");
    bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_LSTICK_RIGHT], flycast_sdl_scancode, "btn_analog_right");

    /* Menu: L2 keyboard binding + Escape (41) if unused. */
    bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_L2], flycast_sdl_scancode, "btn_menu");
    bind_list_add_code(&bl, 41, "btn_menu");
    /* Fast-forward: R2 keyboard binding + Tab (43) if unused. */
    bind_list_add_csv(&bl, cfg->keyboard[GIZLET_KB_R2], flycast_sdl_scancode, "btn_fforward");
    bind_list_add_code(&bl, 43, "btn_fforward");

    char tmp_name[256];
    FILE *out = NULL;
    if (safe_create_tmp_at(dirfd, "kb_map", tmp_name, sizeof(tmp_name), &out) != 0) {
        return -1;
    }

    int err = 0;
    if (fprintf(out, "[digital]\n") < 0) {
        err = 1;
    }
    for (size_t i = 0; !err && i < bl.count; i++) {
        if (fprintf(out, "bind%zu = %d:%s\n", i, bl.codes[i], bl.keys[i]) < 0) {
            err = 1;
        }
    }
    if (!err && fprintf(out,
                        "\n[emulator]\n"
                        "dead_zone = %d\n"
                        "mapping_name = Keyboard\n"
                        "rumble_power = 100\n"
                        "saturation = 100\n"
                        "version = 3\n",
                        cfg->deadzone_pct) < 0) {
        err = 1;
    }

    if (err) {
        fclose(out);
        unlinkat(dirfd, tmp_name, 0);
        return -1;
    }
    return safe_finish_replace_at(dirfd, tmp_name, filename, out);
}

int flycast_apply_save_config(const char *save_dir, const char *content_dir,
                              const char *gizlet_lang, const char *input_sh_text) {
    int save_fd = safe_open_dir_root(save_dir);
    if (save_fd < 0) return -1;

    int config_root_fd = safe_mkdir_open_at(save_fd, "config");
    int data_root_fd = safe_mkdir_open_at(save_fd, "data");
    close(save_fd);
    if (config_root_fd < 0 || data_root_fd < 0) {
        if (config_root_fd >= 0) close(config_root_fd);
        if (data_root_fd >= 0) close(data_root_fd);
        return -1;
    }

    int data_flycast_fd = safe_mkdir_open_at(data_root_fd, "flycast");
    close(data_root_fd);
    if (data_flycast_fd >= 0) {
        close(data_flycast_fd);
    } else {
        close(config_root_fd);
        return -1;
    }

    int cfg_fd = safe_mkdir_open_at(config_root_fd, "flycast");
    close(config_root_fd);
    if (cfg_fd < 0) return -1;

    int map_fd = safe_mkdir_open_at(cfg_fd, "mappings");
    if (map_fd < 0) {
        close(cfg_fd);
        return -1;
    }

    struct flycast_input_cfg cfg;
    flycast_parse_input_sh(input_sh_text, &cfg);

    const char *ui_lang = flycast_ui_lang_from_env(gizlet_lang);
    const char *content = (content_dir && content_dir[0]) ? content_dir : "/game";

    int rc = -1;
    if (set_ini_key_at(cfg_fd, "emu.cfg", "config", "UILanguage", ui_lang, 0) != 0) goto out;
    if (set_ini_key_at(cfg_fd, "emu.cfg", "config", "Dreamcast.ContentPath", content, 0) != 0) goto out;
    if (set_ini_key_at(cfg_fd, "emu.cfg", "config", "pvr.rend", "0", 1) != 0) goto out;
    if (set_ini_key_at(cfg_fd, "emu.cfg", "config", "rend.Resolution", "480", 1) != 0) goto out;
    if (set_ini_key_at(cfg_fd, "emu.cfg", "config", "rend.ThreadedRendering", "yes", 1) != 0) goto out;
    if (set_ini_key_at(cfg_fd, "emu.cfg", "config", "rend.vsync", "yes", 1) != 0) goto out;
    if (set_ini_key_at(cfg_fd, "emu.cfg", "config", "Dynarec.Enabled", "yes", 1) != 0) goto out;
    if (set_ini_key_at(cfg_fd, "emu.cfg", "config", "FetchBoxart", "no", 1) != 0) goto out;
    if (set_ini_key_at(cfg_fd, "emu.cfg", "audio", "backend", "alsa", 1) != 0) goto out;
    if (set_ini_key_at(cfg_fd, "emu.cfg", "window", "fullscreen", "yes", 0) != 0) goto out;

    if (write_r36s_mapping_at(map_fd, "SDL_r36s_Gamepad.cfg", &cfg, 0) != 0) goto out;
    if (write_r36s_mapping_at(map_fd, "SDL_r36s_Gamepad_arcade.cfg", &cfg, 1) != 0) goto out;
    if (write_keyboard_mapping_at(map_fd, "SDL_Keyboard.cfg", &cfg, 0) != 0) goto out;
    if (write_keyboard_mapping_at(map_fd, "SDL_Keyboard_arcade.cfg", &cfg, 1) != 0) goto out;
    rc = 0;

out:
    close(map_fd);
    close(cfg_fd);
    return rc;
}
