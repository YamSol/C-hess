#ifndef UI_H
#define UI_H

#include <stdbool.h>

#include "app.h"

typedef struct Ui Ui;

typedef enum {
    UI_ACTION_NONE = 0,
    /* shell */
    UI_ACTION_BRAND_HOME,
    UI_ACTION_CHAT_TOGGLE,
    UI_ACTION_SETTINGS_TOGGLE,
    /* home */
    UI_ACTION_HOME_LOCAL,
    UI_ACTION_HOME_HOST,
    UI_ACTION_HOME_JOIN,
    UI_ACTION_RELAY_EDIT,
    UI_ACTION_RELAY_SAVE,
    UI_ACTION_RELAY_CANCEL,
    /* host / room / join modals */
    UI_ACTION_MODAL_CLOSE,
    UI_ACTION_HOST_SIDE,
    UI_ACTION_HOST_OPEN,
    UI_ACTION_ROOM_COPY,
    UI_ACTION_JOIN_SUBMIT,
    UI_ACTION_JOIN_TRY_AGAIN,
    /* confirms and system dialogs */
    UI_ACTION_CONFIRM_RESIGN,
    UI_ACTION_CONFIRM_LEAVE,
    UI_ACTION_SYS_LEAVE,
    /* settings */
    UI_ACTION_SETTINGS_CLOSE,
    UI_ACTION_SETTINGS_THEME,
    UI_ACTION_SETTINGS_BOARD,
    UI_ACTION_SETTINGS_PIECES,
    UI_ACTION_SETTINGS_SOUND,
    UI_ACTION_SETTINGS_COORDINATES,
    /* chat */
    UI_ACTION_CHAT_CLOSE,
    UI_ACTION_CHAT_QUICK,
    UI_ACTION_CHAT_SEND,
    /* table */
    UI_ACTION_TABLE_SQUARE,
    UI_ACTION_TABLE_PROMOTION,
    UI_ACTION_TABLE_PROMOTION_CANCEL,
    UI_ACTION_TABLE_FLIP,
    UI_ACTION_TABLE_NAV,
    UI_ACTION_TABLE_RETURN_LIVE,
    UI_ACTION_TABLE_UNDO,
    UI_ACTION_TABLE_DRAW,
    UI_ACTION_TABLE_CLAIM,
    UI_ACTION_TABLE_ACCEPT_DRAW,
    UI_ACTION_TABLE_DECLINE_DRAW,
    UI_ACTION_TABLE_RESIGN,
    UI_ACTION_TABLE_LEAVE,
    UI_ACTION_TABLE_REMATCH,
    UI_ACTION_TABLE_ACCEPT_REMATCH,
    UI_ACTION_TABLE_DECLINE_REMATCH
} UiActionType;

typedef struct {
    UiActionType type;
    int value;
    Square square;
} UiAction;

typedef struct {
    float mouse_x;
    float mouse_y;
    bool mouse_pressed;
    bool mouse_down;
    bool mouse_released;
    bool mouse_right_pressed;
    bool mouse_right_down;
    bool mouse_right_released;
    bool key_up;
    bool key_down;
    bool key_left;
    bool key_right;
    bool key_confirm;
    bool key_back;
    bool key_backspace;
    char typed[16];
    int typed_count;
    bool paste;
} UiInput;

Ui *ui_create(void);
void ui_destroy(Ui *ui);

UiInput ui_poll_input(void);
UiAction ui_hit_test(float x, float y, const App *app);
void ui_draw(Ui *ui, App *app);

/* Shared geometry helpers for pointer events handled by app.c. */
bool ui_board_square_at(const App *app, float x, float y, Square *out);
bool ui_promotion_option_at(const App *app, float x, float y, PieceType *out);
void ui_clipboard_set(const char *text);
const char *ui_clipboard_get(void);

#endif /* UI_H */
