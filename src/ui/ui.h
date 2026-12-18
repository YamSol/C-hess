#ifndef UI_H
#define UI_H

#include <stdbool.h>

#include "app.h"

typedef struct Ui Ui;

typedef struct {
    float mouse_x;
    float mouse_y;
    bool mouse_clicked;
    bool key_up;
    bool key_down;
    bool key_confirm;
    bool key_back;
} UiInput;

Ui *ui_create(void);
void ui_destroy(Ui *ui);

UiInput ui_poll_input(void);
int ui_menu_hit_test(float x, float y);
void ui_draw(Ui *ui, const App *app);

#endif /* UI_H */
