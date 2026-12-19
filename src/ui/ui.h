#ifndef UI_H
#define UI_H

#include <stdbool.h>

#include "app.h"

typedef struct Ui Ui;

typedef enum {
    UI_ACTION_NONE = 0,
    UI_ACTION_MENU_ITEM,
    UI_ACTION_LOBBY_BACK,
    UI_ACTION_HOST_COLOR,
    UI_ACTION_HOST_OPEN_ROOM,
    UI_ACTION_HOST_CANCEL,
    UI_ACTION_JOIN_SUBMIT,
    UI_ACTION_JOIN_CLEAR,
    UI_ACTION_TABLE_SQUARE,
    UI_ACTION_TABLE_UNDO,
    UI_ACTION_TABLE_NEW_GAME,
    UI_ACTION_TABLE_FLIP,
    UI_ACTION_TABLE_LEAVE,
    UI_ACTION_TABLE_OFFER_DRAW,
    UI_ACTION_TABLE_ACCEPT_DRAW,
    UI_ACTION_TABLE_DECLINE_DRAW,
    UI_ACTION_TABLE_CLAIM_DRAW,
    UI_ACTION_TABLE_RESIGN,
    UI_ACTION_TABLE_REQUEST_REMATCH,
    UI_ACTION_TABLE_ACCEPT_REMATCH,
    UI_ACTION_TABLE_DECLINE_REMATCH,
    UI_ACTION_TABLE_RESYNC,
    UI_ACTION_TABLE_RETURN_MENU,
    UI_ACTION_PROMOTION
} UiActionType;

typedef struct {
    UiActionType type;
    int value;
    Square square;
} UiAction;

typedef struct {
    float mouse_x;
    float mouse_y;
    bool mouse_clicked;
    bool key_up;
    bool key_down;
    bool key_confirm;
    bool key_back;
    bool key_backspace;
    char typed[16];
    int typed_count;
} UiInput;

Ui *ui_create(void);
void ui_destroy(Ui *ui);

UiInput ui_poll_input(void);
UiAction ui_hit_test(float x, float y, const App *app);
void ui_draw(Ui *ui, const App *app);

#endif /* UI_H */
