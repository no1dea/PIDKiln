#pragma once
/*
 * LCD types, state, and drawing entry points.
 * U8g2 helpers are local-UI builds only, so headless sketches can include this
 * header for the load_msg / LCD_* prototypes without pulling U8g2.
 */
#include "PIDKiln.h"

typedef enum {
  SCR_MAIN_VIEW,
  SCR_MENU,
  SCR_PROGRAM_LIST,
  SCR_PROGRAM_SHOW,
  SCR_PROGRAM_DELETE,
  SCR_PROGRAM_FULL,
  SCR_QUICK_PROGRAM,
  SCR_ABOUT,
  SCR_PREFERENCES,
  SCR_OTHER
} LCD_State_enum;

typedef enum {
  MAIN_VIEW1,
  MAIN_VIEW2,
  MAIN_VIEW3,
  MAIN_end
} LCD_MAIN_View_enum;

typedef enum {
  M_SCR_MAIN_VIEW,
  M_LIST_PROGRAMS,
  M_QUICK_PROGRAM,
  M_INFORMATIONS,
  M_PREFERENCES,
  M_CONNECT_WIFI,
  M_ABOUT,
  M_RESTART,
  M_END
} LCD_SCR_MENU_Item_enum;

extern LCD_State_enum LCD_State;
extern LCD_MAIN_View_enum LCD_Main;
extern LCD_SCR_MENU_Item_enum LCD_Menu;
extern const char *Menu_Names[];

typedef enum {
  P_EXIT,
  P_SHOW,
  P_LOAD,
  P_DELETE,
  P_end
} LCD_PSCR_MENU_Item_enum;

extern const char *Prog_Menu_Names[];
extern const uint8_t Prog_Menu_Size;

extern const uint8_t SCR_MENU_LINES;
extern const uint8_t SCR_MENU_SPACE;
extern const uint8_t SCR_MENU_MIDDLE;

void load_msg(char msg[MAX_CHARS_PL]);
boolean return_LCD_string(char *msg, char *rest, int mod, uint16_t screen_w = SCREEN_W);
void LCD_Display_program_summary(int dir = 0, byte load_prg = 0);
void LCD_Display_quick_program(int dir = 0, byte pos = 0);
void LCD_display_mainv1();
void LCD_display_mainv2();
void LCD_display_mainv3(int dir = 0, byte ctrl = 0);
void LCD_display_main_view();
void LCD_display_menu();
void LCD_display_programs();
void LCD_Display_program_delete(int dir = 0, boolean pressed = 0);
void LCD_Display_program_full(int dir = 0);
void LCD_Display_info();
void LCD_Display_prefs(int dir = 0);
void LCD_Display_about();
void Setup_LCD(void);
void Setup_Input(void);
void LCD_Reconect_WiFi();

#if PK_FEATURE_LOCAL_UI
#include <U8g2lib.h>

#define FONT4 u8g2_font_p01type_tr
#define FONT5 u8g2_font_micro_tr
#define FONT6 u8g2_font_5x8_tr
#define FONT7 u8g2_font_6x10_tr
#define FONT8 u8g2_font_bitcasual_tr

extern U8G2_ST7920_128X64_F_HW_SPI u8g2;

void DrawVline(uint16_t x, uint16_t y, uint16_t h);
void Draw_Marked_string(char *str, uint8_t pos);
void DrawMenuEl(char *msg, uint16_t y, uint8_t cnt, uint8_t el, boolean sel);
#endif
