#ifndef OPTIONS_MENU_H
#define OPTIONS_MENU_H
#include "recomp_game.h"

/* See options_menu.c. Guest addresses are uint32_t. */
extern Row g_language_row;
void     options_menu_language_default(void);   /* before the settings are read */
void     options_menu_language_start(void);     /* after */
void     options_menu_setting(Row *r);          /* one has been changed */
uint32_t options_menu_text(uint32_t key);
enum { GROUP_LOAD, GROUP_UNLOAD, GROUP_LOOK };
uint32_t options_menu_group(uint32_t name, int what);   /* the game is about to */
int      options_menu_is_property(uint32_t name);
uint32_t options_menu_property(uint32_t name, uint32_t like);
void     options_menu_changed(void);
void     options_menu_frame(void);       /* the game is about to end a batch of drawing */
void     options_menu_label(uint32_t out);   /* a 3D point put on the screen */
uint32_t options_menu_file(uint32_t name, int *which);
void     options_menu_open(uint32_t tokenizer, int which);

#endif
