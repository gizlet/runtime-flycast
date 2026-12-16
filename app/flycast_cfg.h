#ifndef FLYCAST_CFG_H
#define FLYCAST_CFG_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FLYCAST_CFG_MAX_STR 512
#define FLYCAST_CFG_MAX_DEADZONE 32

enum {
    GIZLET_BTN_UP = 0,
    GIZLET_BTN_DOWN,
    GIZLET_BTN_LEFT,
    GIZLET_BTN_RIGHT,
    GIZLET_BTN_A,
    GIZLET_BTN_B,
    GIZLET_BTN_X,
    GIZLET_BTN_Y,
    GIZLET_BTN_L1,
    GIZLET_BTN_R1,
    GIZLET_BTN_L2,
    GIZLET_BTN_R2,
    GIZLET_BTN_SELECT,
    GIZLET_BTN_START,
    GIZLET_BTN_L3,
    GIZLET_BTN_R3,
    GIZLET_BTN_COUNT
};

enum {
    GIZLET_KB_UP = 0,
    GIZLET_KB_DOWN,
    GIZLET_KB_LEFT,
    GIZLET_KB_RIGHT,
    GIZLET_KB_A,
    GIZLET_KB_B,
    GIZLET_KB_X,
    GIZLET_KB_Y,
    GIZLET_KB_L1,
    GIZLET_KB_R1,
    GIZLET_KB_L2,
    GIZLET_KB_R2,
    GIZLET_KB_SELECT,
    GIZLET_KB_START,
    GIZLET_KB_L3,
    GIZLET_KB_R3,
    GIZLET_KB_LSTICK_UP,
    GIZLET_KB_LSTICK_DOWN,
    GIZLET_KB_LSTICK_LEFT,
    GIZLET_KB_LSTICK_RIGHT,
    GIZLET_KB_RSTICK_UP,
    GIZLET_KB_RSTICK_DOWN,
    GIZLET_KB_RSTICK_LEFT,
    GIZLET_KB_RSTICK_RIGHT,
    GIZLET_KB_COUNT
};

struct flycast_input_cfg {
    int swap_ab;
    int deadzone_pct;
    char gamepad[GIZLET_BTN_COUNT][FLYCAST_CFG_MAX_STR];
    char keyboard[GIZLET_KB_COUNT][FLYCAST_CFG_MAX_STR];
};

const char *flycast_ui_lang_from_env(const char *gizlet_lang);

void flycast_parse_input_sh(const char *sh_text, struct flycast_input_cfg *out);

/* Maps a Gizlet logical gamepad position (e.g. "east", "left_shoulder") to
 * the r36s_Gamepad SDL joystick button index, or -1 if unsupported/reserved
 * ("guide" always returns -1 because Gizlet OS owns Fn). */
int flycast_r36s_gamepad_btn(const char *pos);

/* Maps a W3C KeyboardEvent.code (e.g. "ArrowUp", "Space", "KeyZ") to an
 * SDL2 SDL_Scancode integer, or -1 if unsupported. */
int flycast_sdl_scancode(const char *w3c_code);

/* Builds an SDL2 SDL_GAMECONTROLLERCONFIG line for r36s_Gamepad from cfg. */
int flycast_build_sdl_gamecontrollerconfig(const struct flycast_input_cfg *cfg,
                                           char *out, size_t out_sz);

int flycast_set_ini_key(const char *path, const char *section, const char *key,
                        const char *value, int only_if_missing);

int flycast_apply_save_config(const char *save_dir, const char *content_dir,
                              const char *gizlet_lang, const char *input_sh_text);

#ifdef __cplusplus
}
#endif

#endif
