#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#ifndef _DARWIN_C_SOURCE
#define _DARWIN_C_SOURCE
#endif

#include "flycast_cfg.h"

#include <assert.h>
#include <dirent.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static char *read_entire_file(const char *path) {
    FILE *f = fopen(path, "rb");
    assert(f != NULL);
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)sz + 1);
    assert(buf != NULL);
    size_t n = fread(buf, 1, (size_t)sz, f);
    buf[n] = '\0';
    fclose(f);
    return buf;
}

static void assert_contains(const char *haystack, const char *needle) {
    if (!strstr(haystack, needle)) {
        fprintf(stderr, "Expected substring not found:\n  needle: %s\n  haystack:\n%s\n", needle, haystack);
        abort();
    }
}

int main(void) {
    /* 1. Language mapping */
    assert(strcmp(flycast_ui_lang_from_env(NULL), "en") == 0);
    assert(strcmp(flycast_ui_lang_from_env("en_US.UTF-8"), "en") == 0);
    assert(strcmp(flycast_ui_lang_from_env("zh_CN"), "zh_CN") == 0);
    assert(strcmp(flycast_ui_lang_from_env("zh-Hans"), "zh_CN") == 0);
    assert(strcmp(flycast_ui_lang_from_env("zh_TW"), "zh_TW") == 0);
    assert(strcmp(flycast_ui_lang_from_env("zh-Hant"), "zh_TW") == 0);
    assert(strcmp(flycast_ui_lang_from_env("zh-HK"), "zh_HK") == 0);
    assert(strcmp(flycast_ui_lang_from_env("ja_JP"), "ja") == 0);
    assert(strcmp(flycast_ui_lang_from_env("ko_KR"), "ko") == 0);

    /* 2. Canonical Xbox 360 bind codes & Guide (Fn) exclusion */
    struct flycast_xbox360_bind xb;
    assert(flycast_xbox360_bind_lookup("south", &xb) && xb.code == 0 && xb.is_axis == 0);
    assert(flycast_xbox360_bind_lookup("east", &xb) && xb.code == 1 && xb.is_axis == 0);
    assert(flycast_xbox360_bind_lookup("west", &xb) && xb.code == 2 && xb.is_axis == 0);
    assert(flycast_xbox360_bind_lookup("north", &xb) && xb.code == 3 && xb.is_axis == 0);
    assert(flycast_xbox360_bind_lookup("left_shoulder", &xb) && xb.code == 4 && xb.is_axis == 0);
    assert(flycast_xbox360_bind_lookup("right_shoulder", &xb) && xb.code == 5 && xb.is_axis == 0);
    assert(flycast_xbox360_bind_lookup("left_trigger", &xb) && xb.code == 2 && xb.is_axis == 1);
    assert(flycast_xbox360_bind_lookup("right_trigger", &xb) && xb.code == 5 && xb.is_axis == 1);
    assert(flycast_xbox360_bind_lookup("dpad_up", &xb) && xb.code == 256 && xb.is_axis == 0);
    assert(!flycast_xbox360_bind_lookup("guide", &xb));
    assert(flycast_sdl_scancode("ArrowUp") == 82);
    assert(flycast_sdl_scancode("Space") == 44);
    assert(flycast_sdl_scancode("Escape") == 41);
    assert(flycast_sdl_scancode("Tab") == 43);
    assert(flycast_sdl_scancode("KeyZ") == 29);

    char tmpdir[] = "/tmp/flycast_cfg_test_XXXXXX";
    char *dir = mkdtemp(tmpdir);
    assert(dir != NULL);

    /* 3. Default Nintendo A/B layout (swap_ab = 0): A=east(1), B=south(0), L1/R1=triggers, L2=menu, R2=fforward */
    const char *sh_default =
        "GIZLET_INPUT_VERSION=1\n"
        "GIZLET_SWAP_AB_RESOLVED=0\n"
        "GIZLET_GAMEPAD_UP=dpad_up\n"
        "GIZLET_GAMEPAD_DOWN=dpad_down\n"
        "GIZLET_GAMEPAD_LEFT=dpad_left\n"
        "GIZLET_GAMEPAD_RIGHT=dpad_right\n"
        "GIZLET_GAMEPAD_A=east\n"
        "GIZLET_GAMEPAD_B=south\n"
        "GIZLET_GAMEPAD_X=north\n"
        "GIZLET_GAMEPAD_Y=west\n"
        "GIZLET_GAMEPAD_L1=left_shoulder\n"
        "GIZLET_GAMEPAD_R1=right_shoulder\n"
        "GIZLET_GAMEPAD_L2=left_trigger,guide\n"
        "GIZLET_GAMEPAD_R2=right_trigger\n"
        "GIZLET_GAMEPAD_SELECT=back\n"
        "GIZLET_GAMEPAD_START=start\n"
        "GIZLET_KEYBOARD_A=Space,KeyK\n"
        "GIZLET_KEYBOARD_B=Backspace,KeyJ\n"
        "GIZLET_DEADZONE_LEFT=0.25\n";

    struct flycast_input_cfg parsed;
    flycast_parse_input_sh(sh_default, &parsed);
    assert(parsed.deadzone_pct == 25);

    assert(flycast_apply_save_config(dir, "/game", "zh_CN", sh_default) == 0);

    char emu_cfg_path[512];
    char dc_map_path[512];
    char arc_map_path[512];
    char kb_map_path[512];
    snprintf(emu_cfg_path, sizeof(emu_cfg_path), "%s/config/flycast/emu.cfg", dir);
    snprintf(dc_map_path, sizeof(dc_map_path), "%s/config/flycast/mappings/SDL_Microsoft X-Box 360 pad.cfg", dir);
    snprintf(arc_map_path, sizeof(arc_map_path), "%s/config/flycast/mappings/SDL_Microsoft X-Box 360 pad_arcade.cfg", dir);
    snprintf(kb_map_path, sizeof(kb_map_path), "%s/config/flycast/mappings/SDL_Keyboard.cfg", dir);

    char *emu = read_entire_file(emu_cfg_path);
    assert_contains(emu, "UILanguage = zh_CN");
    assert_contains(emu, "Dreamcast.ContentPath = /game");
    assert_contains(emu, "pvr.rend = 0");
    assert_contains(emu, "rend.Resolution = 480");
    assert_contains(emu, "backend = alsa");
    assert_contains(emu, "fullscreen = yes");
    free(emu);

    char *dc_map = read_entire_file(dc_map_path);
    assert_contains(dc_map, "mapping_name = Microsoft X-Box 360 pad");
    assert_contains(dc_map, "triggers = 2,5");
    assert_contains(dc_map, "dead_zone = 25");
    assert_contains(dc_map, "= 1:btn_a\n");
    assert_contains(dc_map, "= 0:btn_b\n");
    assert_contains(dc_map, "= 3:btn_x\n");
    assert_contains(dc_map, "= 2:btn_y\n");
    assert_contains(dc_map, "= 4:btn_trigger_left\n");
    assert_contains(dc_map, "= 5:btn_trigger_right\n");
    assert_contains(dc_map, "= 256:btn_dpad1_up\n");
    assert_contains(dc_map, "= 2+:btn_menu\n");
    assert_contains(dc_map, "= 5+:btn_fforward\n");
    /* Guide button (8) must never be bound even if present in input_sh */
    assert(strstr(dc_map, "= 8:") == NULL);
    free(dc_map);

    char *arc_map = read_entire_file(arc_map_path);
    assert_contains(arc_map, "= 1:btn_a\n");
    assert_contains(arc_map, "= 0:btn_b\n");
    assert_contains(arc_map, "= 3:btn_c\n");
    assert_contains(arc_map, "= 2:btn_x\n");
    assert_contains(arc_map, "= 5:btn_y\n");
    assert_contains(arc_map, "= 4:btn_z\n");
    assert_contains(arc_map, "= 6:btn_d\n");
    assert_contains(arc_map, "= 2+:btn_menu\n");
    assert_contains(arc_map, "= 5+:btn_fforward\n");
    assert(strstr(arc_map, "= 8:") == NULL);
    free(arc_map);

    char *kb_map = read_entire_file(kb_map_path);
    assert_contains(kb_map, "= 44:btn_a\n");
    assert_contains(kb_map, "= 29:btn_menu\n");
    assert_contains(kb_map, "= 41:btn_menu\n");
    assert_contains(kb_map, "= 6:btn_fforward\n");
    assert_contains(kb_map, "= 43:btn_fforward\n");
    free(kb_map);

    /* 4. Preserve user-edited rendering settings while syncing language and swapped A/B */
    assert(flycast_set_ini_key(emu_cfg_path, "config", "rend.Resolution", "240", 0) == 0);
    const char *sh_swapped =
        "GIZLET_INPUT_VERSION=1\n"
        "GIZLET_SWAP_AB_RESOLVED=1\n"
        "GIZLET_GAMEPAD_A=south\n"
        "GIZLET_GAMEPAD_B=east\n"
        "GIZLET_DEADZONE_LEFT=1.9\n"; /* Invalid -> clamped to default 20% */
    assert(flycast_apply_save_config(dir, "/game", "ja_JP", sh_swapped) == 0);

    emu = read_entire_file(emu_cfg_path);
    assert_contains(emu, "UILanguage = ja");
    assert_contains(emu, "rend.Resolution = 240");
    free(emu);

    dc_map = read_entire_file(dc_map_path);
    assert_contains(dc_map, "dead_zone = 20");
    assert_contains(dc_map, "= 0:btn_a\n");
    assert_contains(dc_map, "= 1:btn_b\n");
    free(dc_map);

    /* 5. Symlink defense: emu.cfg, mapping file, and config/flycast dir */
    char victim_file[512];
    snprintf(victim_file, sizeof(victim_file), "%s/victim.txt", dir);
    FILE *vf = fopen(victim_file, "wb");
    assert(vf != NULL);
    assert(fwrite("SAFE_SENTINEL", 1, 13, vf) == 13);
    assert(fclose(vf) == 0);

    assert(unlink(emu_cfg_path) == 0);
    assert(symlink(victim_file, emu_cfg_path) == 0);
    assert(flycast_apply_save_config(dir, "/game", "en", sh_swapped) == -1);
    char *vcontent = read_entire_file(victim_file);
    assert(strcmp(vcontent, "SAFE_SENTINEL") == 0);
    free(vcontent);
    assert(unlink(emu_cfg_path) == 0);

    assert(flycast_apply_save_config(dir, "/game", "en", sh_swapped) == 0);
    assert(unlink(dc_map_path) == 0);
    assert(symlink(victim_file, dc_map_path) == 0);
    assert(flycast_apply_save_config(dir, "/game", "en", sh_swapped) == -1);
    vcontent = read_entire_file(victim_file);
    assert(strcmp(vcontent, "SAFE_SENTINEL") == 0);
    free(vcontent);
    assert(unlink(dc_map_path) == 0);

    /* Restore valid config before testing write/close error preservation. */
    assert(flycast_apply_save_config(dir, "/game", "en", sh_swapped) == 0);

    /* 6. Preserve original emu.cfg if disk-full / RLIMIT_FSIZE fails mid-write */
    char *orig_emu = read_entire_file(emu_cfg_path);
    pid_t pid = fork();
    assert(pid >= 0);
    if (pid == 0) {
        signal(SIGXFSZ, SIG_IGN);
        struct rlimit rl = {16, 16};
        assert(setrlimit(RLIMIT_FSIZE, &rl) == 0);
        assert(flycast_set_ini_key(emu_cfg_path, "config", "UILanguage", "ko", 0) == -1);
        _exit(0);
    }
    int status = 0;
    assert(waitpid(pid, &status, 0) == pid);
    assert(WIFEXITED(status) && WEXITSTATUS(status) == 0);

    char *after_emu = read_entire_file(emu_cfg_path);
    assert(strcmp(orig_emu, after_emu) == 0);
    free(orig_emu);
    free(after_emu);

    char cfg_dir[512];
    snprintf(cfg_dir, sizeof(cfg_dir), "%s/config/flycast", dir);
    DIR *sd = opendir(cfg_dir);
    assert(sd != NULL);
    struct dirent *de;
    while ((de = readdir(sd)) != NULL) {
        assert(strstr(de->d_name, ".tmp.") == NULL);
    }
    closedir(sd);

    /* 7. Crafted symlink directory config/flycast -> victim_dir must fail without writes */
    char victim_dir[512];
    snprintf(victim_dir, sizeof(victim_dir), "%s/victim_dir", dir);
    assert(mkdir(victim_dir, 0755) == 0);
    char clear_cmd[600];
    snprintf(clear_cmd, sizeof(clear_cmd), "rm -rf '%s/config/flycast'", dir);
    assert(system(clear_cmd) == 0);
    assert(symlink(victim_dir, cfg_dir) == 0);
    assert(flycast_apply_save_config(dir, "/game", "en", sh_swapped) == -1);
    char victim_ini[560];
    snprintf(victim_ini, sizeof(victim_ini), "%s/emu.cfg", victim_dir);
    assert(access(victim_ini, F_OK) != 0);

    char cmd[600];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", dir);
    assert(system(cmd) == 0);

    printf("flycast_cfg_test: ALL PASSED\n");
    return 0;
}
