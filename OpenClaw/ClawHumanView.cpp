// Modifications for iOS platform by Felix Tudoran (c) 2026
// These changes apply only to the iOS adaptation.
// Original code from the OpenClaw project: https://github.com/pjasicek/OpenClaw
// The original project is licensed under GPL-3.0 license.
// This file may be distributed under the same terms as the original project.

#include "ClawHumanView.h"
#include "ClawGameLogic.h"
#include "ActorController.h"
#include "Engine/UserInterface/GameHUD.h"
#include "Engine/Resource/Loaders/XmlLoader.h"
#include <SDL2/SDL_ttf.h>
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif
#if defined(__APPLE__) && TARGET_OS_IPHONE
#include "Engine/UserInterface/Touch/GamepadController.h"
#endif

//---------------------------------------------------------------------------------------------------------------------
// ClawHumanView
//---------------------------------------------------------------------------------------------------------------------

ClawHumanView::ClawHumanView(SDL_Renderer* renderer)
    : HumanView(renderer),
      m_pStartupNotifTexture(NULL),
      m_startupNotifRemainingMs(0),
      m_prevGamepadConnected(false)
{
    RegisterAllDelegates();

    m_pCamera->SetSize((uint32)g_pApp->GetWindowSize().x, (uint32)g_pApp->GetWindowSize().y);

    Point startingPos = Point(400, 4500);
    m_pCamera->VSetPosition(startingPos);

    m_pFreeCameraController.reset(new MovementController(m_pCamera));

    m_pKeyboardHandler = m_pFreeCameraController;
    m_pPointerHandler = m_pFreeCameraController;
    m_pTouchHandler = m_pFreeCameraController;
    g_pApp->RegisterTouchRecognizers(*m_pFreeCameraController);
}

ClawHumanView::~ClawHumanView()
{
    RemoveAllDelegates();
#if defined(__APPLE__) && TARGET_OS_IPHONE
    SDL_DestroyTexture(m_pStartupNotifTexture);
#endif
}

void ClawHumanView::VOnRender(uint32 msDiff)
{
#if defined(__APPLE__) && TARGET_OS_IPHONE
    if (m_pStartupNotifTexture && m_startupNotifRemainingMs > 0)
    {
        SetPostponeRenderPresent(true);
        HumanView::VOnRender(msDiff);
        SetPostponeRenderPresent(false);

        SDL_Renderer* renderer = g_pApp->GetRenderer();
        Point scale = g_pApp->GetScale();
        Point windowSize = g_pApp->GetWindowSize();

        SDL_Rect textRect;
        SDL_QueryTexture(m_pStartupNotifTexture, NULL, NULL, &textRect.w, &textRect.h);

        int logicalW = (int)(windowSize.x / scale.x);
        int logicalH = (int)(windowSize.y / scale.y);
        textRect.x = (logicalW - textRect.w) / 2;
        textRect.y = (logicalH - textRect.h) / 2;

        SDL_Rect bgRect = { textRect.x - 6, textRect.y - 4, textRect.w + 12, textRect.h + 8 };
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 180);
        SDL_RenderFillRect(renderer, &bgRect);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
        SDL_RenderCopy(renderer, m_pStartupNotifTexture, NULL, &textRect);

        SDL_RenderPresent(renderer);
        return;
    }
#endif
    HumanView::VOnRender(msDiff);
}

bool ClawHumanView::VOnEvent(SDL_Event& event)
{
    if (HumanView::VOnEvent(event))
    {
        return true;
    }
    
    // Handle game specific events
    return false;
}

void ClawHumanView::VOnUpdate(uint32 msDiff)
{
    // Update engine, then game specific stuff
    HumanView::VOnUpdate(msDiff);

#if defined(__APPLE__) && TARGET_OS_IPHONE
    {
        bool connected = GamepadIsConnected();
        if (connected && !m_prevGamepadConnected)
        {
            // Gamepad just connected (or first frame after BT reconnects).
            // Create the notification overlay at a larger font size.
            SDL_DestroyTexture(m_pStartupNotifTexture);
            m_pStartupNotifTexture = NULL;

            const std::string& fontPath = g_pApp->GetGameConfig()->consoleFontName;
            TTF_Font* pBigFont = TTF_OpenFont(fontPath.c_str(), 36);
            if (pBigFont)
            {
                SDL_Surface* pSurface = TTF_RenderText_Blended(
                    pBigFont,
                    "Gamepad Connected. On-screen controls disabled",
                    { 255, 255, 0, 255 });
                if (pSurface)
                {
                    m_pStartupNotifTexture = SDL_CreateTextureFromSurface(g_pApp->GetRenderer(), pSurface);
                    SDL_FreeSurface(pSurface);
                }
                TTF_CloseFont(pBigFont);
            }
            m_startupNotifRemainingMs = 4000;
        }
        m_prevGamepadConnected = connected;

        if (m_startupNotifRemainingMs > 0)
        {
            m_startupNotifRemainingMs -= (int)msDiff;
            if (m_startupNotifRemainingMs <= 0)
            {
                m_startupNotifRemainingMs = 0;
                SDL_DestroyTexture(m_pStartupNotifTexture);
                m_pStartupNotifTexture = NULL;
            }
        }
        // No separate HUD path needed; overlay works at any game state.
    }
#endif

    // Actor controller has higher priority
    if (m_pActorController)
    {
        m_pActorController->OnUpdate(msDiff);
    }
    else if (m_pFreeCameraController)
    {
        m_pFreeCameraController->OnUpdate(msDiff);
    }
}

void ClawHumanView::VOnAttach(uint32 gameViewId, uint32 actorId)
{
    HumanView::VOnAttach(gameViewId, actorId);
}

void ClawHumanView::VSetControlledActor(uint32 actorId)
{
    m_pControlledActor = static_pointer_cast<SceneNode>(m_pScene->FindActor(actorId));

    if (!m_pControlledActor)
    {
        LOG_ERROR("Trying to assign control to invalid actor. Id: " + ToStr(actorId));
        return;
    }

    HumanView::VSetControlledActor(actorId);

    /*m_pFreeCameraController.reset(new MovementController(m_pCamera));
    m_pKeyboardHandler = m_pFreeCameraController;
    m_pPointerHandler = m_pFreeCameraController;*/

    m_pActorController.reset(new ActorController(m_pControlledActor));
    m_pKeyboardHandler = m_pActorController;
    m_pPointerHandler = m_pActorController;
    m_pTouchHandler = m_pActorController;
    g_pApp->RegisterTouchRecognizers(*m_pActorController);

    m_pCamera->SetTarget(m_pControlledActor);
}

bool ClawHumanView::VLoadGameDelegate(TiXmlElement* pLevelXmlElem, LevelData* pLevelData)
{
    if (!HumanView::VLoadGameDelegate(pLevelXmlElem, pLevelData))
    {
        return false;
    }

    if (!m_pHUD->Initialize(g_pApp->GetRenderer(), m_pCamera))
    {
        LOG_ERROR("Failed to create in-game HUD");
        return false;
    }

    TiXmlElement* pXmlIngameMenuRoot = XmlResourceLoader::LoadAndReturnRootXmlElement("INGAME_MENU.XML");
    assert(pXmlIngameMenuRoot != NULL);

    m_pIngameMenu.reset(new ScreenElementMenu(g_pApp->GetRenderer()));
    if (!m_pIngameMenu->Initialize(pXmlIngameMenuRoot))
    {
        LOG_ERROR("Failed to create in-game Menu");
        return false;
    }

    m_ScreenElements.push_back(m_pHUD);
    m_ScreenElements.push_back(m_pIngameMenu);
    m_pIngameMenu->VSetVisible(false);

    return true;
}

//=====================================================================================================================
// ClawHumanView: Private implementations
//=====================================================================================================================

void ClawHumanView::RegisterAllDelegates()
{

}

void ClawHumanView::RemoveAllDelegates()
{

}