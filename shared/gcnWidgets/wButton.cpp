#include "wButton.h"
#include "guichan/exception.hpp"
#include "guichan/font.hpp"
#include "guichan/graphics.hpp"
#include "guichan/key.hpp"
#include "guichan/mouseevent.hpp"
#include "guichan/mouseinput.hpp"
#include "../../WapMap/cInterfaceSheet.h"
#include <algorithm>
#include <cmath>

extern HGE *hge;

namespace SHR {
    void RenderIcon(hgeSprite *icon, float x, float y, float width, float height) {
        const float w = icon->GetWidth(), h = icon->GetHeight();
        if (w <= 0 || h <= 0) return;
        // The editor's icons have an empty edge in their 32x32, images of a game don't.
        const float share = width >= 32 && (w != 32 || h != 32) ? 0.75f : 1.f;
        const float scale = std::min({1.f, width * share / w, height * share / h});
        float hotX, hotY;
        icon->GetHotSpot(&hotX, &hotY);
        icon->SetFlip(false, false, true); // the map draws the same images
        icon->RenderEx(floor(x + (width - w * scale) / 2) + hotX * scale, floor(y + (height - h * scale) / 2) + hotY * scale,
                       0, scale, scale);
    }

    But::But(cInterfaceSheet *Parts)
            : mHasMouse(false),
              mKeyboardFocus(false),
              mMousePressed(false),
              mAlignment(Graphics::CENTER),
              mSpacing(4) {
        setFocusable(true);
        setFrameSize(0);

        addMouseListener(this);
        addKeyListener(this);
        addFocusListener(this);
        hGfx = Parts;
        sprIcon = NULL;
        colIcon = 0xFFFFFFFF;
        bRenderBG = 1;
        fTimer = 0;
        bBlinkState = 0;
        adjustSize();
    }

    But::But(cInterfaceSheet *Parts, const std::string &caption)
            : mCaption(caption),
              mHasMouse(false),
              mKeyboardFocus(false),
              mMousePressed(false),
              mAlignment(Graphics::CENTER),
              mSpacing(4) {
        setFocusable(true);
        setFrameSize(0);

        addMouseListener(this);
        addKeyListener(this);
        addFocusListener(this);
        hGfx = Parts;
        sprIcon = NULL;
        colIcon = 0xFFFFFFFF;
        bRenderBG = 1;
        fTimer = 0;
        bBlinkState = 0;
        adjustSize();
    }

    But::But(cInterfaceSheet *Parts, hgeSprite *psprIcon)
            : mHasMouse(false),
              mKeyboardFocus(false),
              mMousePressed(false),
              mAlignment(Graphics::CENTER),
              mSpacing(4) {
        setFocusable(true);
        setFrameSize(0);

        addMouseListener(this);
        addKeyListener(this);
        addFocusListener(this);
        hGfx = Parts;
        sprIcon = psprIcon;
        colIcon = 0xFFFFFFFF;
        bRenderBG = true;
        fTimer = 0;
        bBlinkState = false;
        adjustSize();
    }

    void But::setCaption(const std::string &caption) {
        mCaption = caption;
    }

    const std::string &But::getCaption() const {
        return mCaption;
    }

    void But::setAlignment(Graphics::Alignment alignment) {
        mAlignment = alignment;
    }

    Graphics::Alignment But::getAlignment() const {
        return mAlignment;
    }

    void But::setSpacing(unsigned int spacing) {
        mSpacing = spacing;
    }

    unsigned int But::getSpacing() const {
        return mSpacing;
    }

    void But::drawButton(cInterfaceSheet *hSheet, int iState, int iX, int iY, int iW, int iH, DWORD dwCol) {
        for (int i = 0; i < 9; i++)
            hSheet->sprButton[iState][i]->SetColor(dwCol);
        hSheet->sprButton[iState][0]->Render(iX, iY);
        hSheet->sprButton[iState][1]->RenderStretch(iX + 4, iY, iX + iW - 4, iY + 4);
        hSheet->sprButton[iState][2]->Render(iX + iW - 4, iY);

        hSheet->sprButton[iState][3]->RenderStretch(iX, iY + 4, iX + 4, iY + iH - 4);
        hSheet->sprButton[iState][4]->RenderStretch(iX + 4, iY + 4, iX + iW - 4, iY + iH - 4);
        hSheet->sprButton[iState][5]->RenderStretch(iX + iW - 4, iY + 4, iX + iW, iY + iH - 4);

        hSheet->sprButton[iState][6]->Render(iX, iY + iH - 4);
        hSheet->sprButton[iState][7]->RenderStretch(iX + 4, iY + iH - 4, iX + iW - 4, iY + iH);
        hSheet->sprButton[iState][8]->Render(iX + iW - 4, iY + iH - 4);
    }

    void But::draw(Graphics *graphics) {

        if (isEnabled() && (isPressed() || bBlinkState || mHasMouse || mKeyboardFocus) && fTimer < 0.2f) {
            fTimer += hge->Timer_GetDelta();
            if (fTimer > 0.2f) fTimer = 0.2f;
        } else if ((!isEnabled() || (!isPressed() && !bBlinkState && !mHasMouse && !mKeyboardFocus)) && fTimer > 0.0f) {
            fTimer -= hge->Timer_GetDelta();
            if (fTimer < 0.0f) fTimer = 0.0f;
        } else if (isEnabled() && fTimer < 0.0f) {
            fTimer += hge->Timer_GetDelta() * 2.5f;
            if (fTimer > 0.0f) fTimer = 0.0f;
        } else if (!isEnabled() && fTimer > -0.2f) {
            fTimer -= hge->Timer_GetDelta() * 2.5f;
            if (fTimer < -0.2f) fTimer = -0.2f;
        }

        ClipRectangle rect = graphics->getCurrentClipArea();
        int x, y;
        getAbsolutePosition(x, y);

        if (bRenderBG) {
            int st = 2;
            if (fTimer == -0.2f) st = 0;
            else if ((isPressed() || bBlinkState) && fTimer == 0.3f) st = 3;
            //else if( fTimer == 0.2f ) st = 3;

            drawButton(hGfx, st, x, y, getWidth(), getHeight(), SETA(0xFFFFFF, getAlpha()));
            if (fTimer != 0) {
                unsigned char p = 0;
                if (fTimer > 0.2f)
                    p = (fTimer - 0.2f) * 10.0f * 125.0f + 130.0f * getAlphaModifier();
                else if (fTimer < 0.0f)
                    p = (fTimer * -1) * 5.0f * 255.0f * getAlphaModifier();
                else
                    p = fTimer * 5.0f * 125.0f * getAlphaModifier();
                drawButton(hGfx, (fTimer < 0 ? 0 : 3), x, y, getWidth(), getHeight(), SETA(0xFFFFFF, p));
            }
        }
        if (getCaption().length() > 0) {
            hge->Gfx_SetClipping(rect.x, rect.y, rect.width, rect.height);

            int textX;
            int textY = getHeight() / 2 - getFont()->getHeight() / 2 - 2;

            int iconW = (sprIcon == 0 ? 0 : sprIcon->GetWidth());
            int textW = getFont()->getWidth(getCaption());
            int iconX = 0;

            switch (getAlignment()) {
                case Graphics::LEFT:
                    textX = mSpacing + iconW + 2 * (iconW > 0);
                    iconX = textX - iconW - 2;
                    break;
                case Graphics::CENTER:
                    textX = getWidth() / 2 + iconW / 2;
                    iconX = textX - textW / 2 - iconW - 2;
                    break;
                case Graphics::RIGHT:
                    textX = getWidth() - mSpacing;
                    iconX = textX - textW - 2 - iconW;
                    break;
                default:
                    throw GCN_EXCEPTION("Unknown alignment.");
            }

            float a = 255.0f * getAlphaModifier();
            if (sprIcon != 0) {
                int iconY = floor((getHeight() - sprIcon->GetHeight()) / 2) - 1;
                sprIcon->SetColor(SETA(colIcon, ((!isEnabled() && !bRenderBG) ? 0.33 : 1) * a));
                sprIcon->Render(x + iconX, y + iconY);
                if (fTimer > 0.0f && isEnabled()) {
                    sprIcon->SetBlendMode(BLEND_COLORMUL | BLEND_ALPHAADD | BLEND_NOZWRITE);
                    sprIcon->SetColor(SETA(0xFFFFFF, fTimer * 5.0f * a));
                    sprIcon->Render(x + iconX, y + iconY);
                    sprIcon->SetBlendMode(BLEND_DEFAULT);
                }
                sprIcon->SetColor(0xFFFFFFFF);
            }

            graphics->setFont(getFont());
            graphics->setColor(gcn::Color(0xe1e1e1, (isEnabled() ? 1 : 0.46) * a));
            graphics->drawText(getCaption(), textX, textY, getAlignment());
        } else if (sprIcon != 0) {
            float a = 255.0f * getAlphaModifier();
            sprIcon->SetColor(SETA(colIcon, ((!isEnabled() && !bRenderBG) ? 0.33 : 1) * a));
            RenderIcon(sprIcon, x, y - 1, getWidth(), getHeight());
            if (fTimer > 0.0f && isEnabled()) {
                sprIcon->SetBlendMode(BLEND_COLORMUL | BLEND_ALPHAADD | BLEND_NOZWRITE);
                sprIcon->SetColor(SETA(0xFFFFFF, fTimer * 5.0f * a));
                RenderIcon(sprIcon, x, y - 1, getWidth(), getHeight());
                sprIcon->SetBlendMode(BLEND_DEFAULT);
            }
            hge->Gfx_SetClipping(rect.x, rect.y, rect.width, rect.height);
            sprIcon->SetColor(0xFFFFFFFF);
        }
        hge->Gfx_SetClipping();
    }

    void But::adjustSize() {
        if (sprIcon != 0) {
            setWidth(sprIcon->GetWidth());
            setHeight(sprIcon->GetHeight());
        } else {
            setWidth(getFont()->getWidth(mCaption) + 2 * mSpacing);
            setHeight(getFont()->getHeight() + 2 * mSpacing);
        }
    }

    bool But::isPressed() const {
        if (mMousePressed) {
            return mHasMouse;
        } else {
            return mKeyboardFocus;
        }
    }

    void But::simulatePress() {
        distributeActionEvent();
    }

    void But::mousePressed(MouseEvent &mouseEvent) {
        if (mouseEvent.getButton() == MouseEvent::LEFT) {
            mMousePressed = true;
            mKeyboardFocus = false;
            mouseEvent.consume();
        }
    }

    void But::mouseExited(MouseEvent &mouseEvent) {
        mHasMouse = false;
    }

    void But::mouseEntered(MouseEvent &mouseEvent) {
        mHasMouse = true;
    }

    void But::mouseReleased(MouseEvent &mouseEvent) {
        if (mouseEvent.getButton() == MouseEvent::LEFT
            && mMousePressed
            && mHasMouse) {
            mMousePressed = false;
            distributeActionEvent();
            mouseEvent.consume();
        } else if (mouseEvent.getButton() == MouseEvent::LEFT) {
            mMousePressed = false;
            mouseEvent.consume();
        }
    }

    void But::mouseDragged(DragEvent &mouseEvent) {
        mouseEvent.consume();
    }

    void But::keyPressed(KeyEvent &keyEvent) {
        Key key = keyEvent.getKey();

        if (key.getValue() == Key::ENTER
            || key.getValue() == Key::SPACE) {
            keyEvent.consume();
        }
    }

    void But::keyReleased(KeyEvent &keyEvent) {
        Key key = keyEvent.getKey();

        if ((key.getValue() == Key::ENTER
             || key.getValue() == Key::SPACE)
            && mKeyboardFocus) {
            distributeActionEvent();
            keyEvent.consume();
        }
    }

    void But::focusGained(const FocusEvent &event) {
        mKeyboardFocus = event.isKeyboardFocus();
    }

    void But::focusLost(const FocusEvent &event) {
        mMousePressed = false;
        mKeyboardFocus = false;
    }

    void But::logic() {
        UpdateTooltip(mHasMouse);
    }
}
