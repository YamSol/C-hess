#include "icons.h"

#include <math.h>

static void line(float x1, float y1, float x2, float y2, float thickness, Color color)
{
    DrawLineEx((Vector2){x1, y1}, (Vector2){x2, y2}, thickness, color);
}

static void filled_triangle(float ax, float ay, float bx, float by, float cx, float cy, Color color)
{
    /* raylib culls one winding order; normalize so the triangle is always drawn. */
    float cross = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
    if (cross > 0.0f) {
        DrawTriangle((Vector2){ax, ay}, (Vector2){cx, cy}, (Vector2){bx, by}, color);
    } else {
        DrawTriangle((Vector2){ax, ay}, (Vector2){bx, by}, (Vector2){cx, cy}, color);
    }
}

void ui_icon_draw(UiIcon icon, float cx, float cy, float size, Color color)
{
    float s = size / 18.0f;
    float th = 1.9f * s;

    switch (icon) {
    case UI_ICON_CHAT: {
        float x = cx - 8.0f * s;
        float y = cy - 6.5f * s;
        float w = 16.0f * s;
        float h = 11.5f * s;
        DrawRectangleRoundedLinesEx((Rectangle){x, y, w, h}, 0.35f, 6, th, color);
        line(x + 4.0f * s, y + h - 0.5f * s, x + 4.0f * s, y + h + 4.2f * s, th, color);
        line(x + 4.0f * s, y + h + 4.2f * s, x + 9.0f * s, y + h - 0.5f * s, th, color);
        break;
    }
    case UI_ICON_GEAR: {
        DrawRing((Vector2){cx, cy}, 3.6f * s, 6.8f * s, 0.0f, 360.0f, 32, color);
        for (int i = 0; i < 8; ++i) {
            float angle = (float)i * 45.0f * 0.017453292f;
            float ca = cosf(angle);
            float sa = sinf(angle);
            line(cx + ca * 6.2f * s, cy + sa * 6.2f * s,
                 cx + ca * 8.6f * s, cy + sa * 8.6f * s, 3.2f * s, color);
        }
        break;
    }
    case UI_ICON_CHEVRON_LEFT:
        line(cx + 3.5f * s, cy - 6.5f * s, cx - 3.0f * s, cy, th, color);
        line(cx - 3.0f * s, cy, cx + 3.5f * s, cy + 6.5f * s, th, color);
        break;
    case UI_ICON_CLOSE:
        line(cx - 5.5f * s, cy - 5.5f * s, cx + 5.5f * s, cy + 5.5f * s, th, color);
        line(cx + 5.5f * s, cy - 5.5f * s, cx - 5.5f * s, cy + 5.5f * s, th, color);
        break;
    case UI_ICON_CHECK:
        line(cx - 6.0f * s, cy + 0.5f * s, cx - 1.8f * s, cy + 4.8f * s, th, color);
        line(cx - 1.8f * s, cy + 4.8f * s, cx + 6.2f * s, cy - 4.2f * s, th, color);
        break;
    case UI_ICON_COPY:
        DrawRectangleRoundedLinesEx((Rectangle){cx - 3.0f * s, cy - 7.0f * s, 9.5f * s, 11.5f * s},
                                    0.2f, 4, th * 0.9f, color);
        DrawRectangleRoundedLinesEx((Rectangle){cx - 6.5f * s, cy - 3.5f * s, 9.5f * s, 11.5f * s},
                                    0.2f, 4, th * 0.9f, color);
        break;
    case UI_ICON_FLIP:
        line(cx - 4.0f * s, cy - 6.0f * s, cx - 4.0f * s, cy + 5.5f * s, th, color);
        filled_triangle(cx - 4.0f * s, cy + 8.5f * s, cx - 8.0f * s, cy + 2.6f * s,
                        cx, cy + 2.6f * s, color);
        line(cx + 4.0f * s, cy + 6.0f * s, cx + 4.0f * s, cy - 5.5f * s, th, color);
        filled_triangle(cx + 4.0f * s, cy - 8.5f * s, cx, cy - 2.6f * s,
                        cx + 8.0f * s, cy - 2.6f * s, color);
        break;
    case UI_ICON_NAV_FIRST:
        line(cx - 6.0f * s, cy - 6.5f * s, cx - 6.0f * s, cy + 6.5f * s, th, color);
        filled_triangle(cx - 3.5f * s, cy, cx + 6.0f * s, cy - 6.5f * s, cx + 6.0f * s, cy + 6.5f * s, color);
        break;
    case UI_ICON_NAV_PREV:
        filled_triangle(cx - 5.5f * s, cy, cx + 6.0f * s, cy - 6.5f * s, cx + 6.0f * s, cy + 6.5f * s, color);
        break;
    case UI_ICON_NAV_NEXT:
        filled_triangle(cx + 5.5f * s, cy, cx - 6.0f * s, cy - 6.5f * s, cx - 6.0f * s, cy + 6.5f * s, color);
        break;
    case UI_ICON_NAV_LAST:
        line(cx + 6.0f * s, cy - 6.5f * s, cx + 6.0f * s, cy + 6.5f * s, th, color);
        filled_triangle(cx + 3.5f * s, cy, cx - 6.0f * s, cy - 6.5f * s, cx - 6.0f * s, cy + 6.5f * s, color);
        break;
    case UI_ICON_TAKEBACK: {
        DrawRing((Vector2){cx, cy + 1.0f * s}, 5.5f * s, 5.5f * s + th * 0.85f, 160.0f, 390.0f, 22, color);
        filled_triangle(cx - 6.6f * s, cy - 4.6f * s, cx - 2.4f * s, cy - 7.2f * s,
                        cx - 2.0f * s, cy - 1.2f * s, color);
        break;
    }
    case UI_ICON_FLAG:
        line(cx - 4.5f * s, cy - 7.5f * s, cx - 4.5f * s, cy + 7.5f * s, th, color);
        line(cx - 4.5f * s, cy - 7.0f * s, cx + 6.0f * s, cy - 3.6f * s, th, color);
        line(cx + 6.0f * s, cy - 3.6f * s, cx - 4.5f * s, cy - 0.2f * s, th, color);
        break;
    case UI_ICON_SEND:
        line(cx - 7.0f * s, cy - 0.5f * s, cx + 7.5f * s, cy - 5.0f * s, th, color);
        line(cx + 7.5f * s, cy - 5.0f * s, cx + 1.0f * s, cy + 6.5f * s, th, color);
        line(cx - 7.0f * s, cy - 0.5f * s, cx + 1.0f * s, cy + 6.5f * s, th, color);
        line(cx - 7.0f * s, cy - 0.5f * s, cx + 1.0f * s, cy + 1.8f * s, th * 0.8f, color);
        break;
    case UI_ICON_EDIT:
        line(cx - 5.5f * s, cy + 5.5f * s, cx + 5.0f * s, cy - 5.0f * s, th, color);
        line(cx - 6.6f * s, cy + 6.6f * s, cx - 4.0f * s, cy + 4.0f * s, th * 1.2f, color);
        line(cx + 3.0f * s, cy - 8.0f * s, cx + 7.2f * s, cy - 3.8f * s, th, color);
        break;
    case UI_ICON_HALF:
        DrawTextEx(GetFontDefault(), "1/2", (Vector2){cx - 7.0f * s, cy - 7.5f * s}, 13.0f * s, 0.0f, color);
        break;
    default:
        break;
    }
}
