#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/CCMouseDispatcher.hpp>
#include <Geode/modify/CCKeyboardDispatcher.hpp>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace {

struct DeathCamState {
    bool isDead = false;
    bool isInspecting = false;
    bool allowReset = false;

    float targetZoom = 1.0f;
    float currentZoom = 1.0f;
    float savedScale = 1.0f;
    CCPoint savedPos = ccp(0.f, 0.f);
    // Posizione esatta sullo schermo del punto di morte (catturata al momento dell'impatto)
    CCPoint deathScreenPos = ccp(0.f, 0.f);
    float deathPercent = 0.f;

    CCLabelBMFont* hudLabel = nullptr;
    PlayLayer* activePlayLayer = nullptr;

    void resetAll() {
        isDead = false;
        isInspecting = false;
        allowReset = false;
        targetZoom = 1.0f;
        currentZoom = 1.0f;
        if (hudLabel) {
            hudLabel->setVisible(false);
        }
    }
};

DeathCamState& state() {
    static DeathCamState s;
    return s;
}

float getMaxZoom() {
    return std::max(2.0f, static_cast<float>(Mod::get()->getSettingValue<double>("max-zoom")));
}

float getZoomStep() {
    return static_cast<float>(Mod::get()->getSettingValue<double>("zoom-step"));
}

bool settingEnabled(char const* key) {
    return Mod::get()->getSettingValue<bool>(key);
}

void restorePlayLayer(PlayLayer* pl) {
    auto& st = state();
    if (!pl) return;
    pl->setScale(st.savedScale);
    pl->setPosition(st.savedPos);
}

void enterInspectMode(PlayLayer* pl) {
    auto& st = state();
    if (!pl || st.isInspecting) return;

    st.isInspecting = true;
    st.savedScale = pl->getScale();
    st.savedPos = pl->getPosition();
    st.currentZoom = 1.0f;
    st.targetZoom = 1.0f;

    if (st.hudLabel) {
        st.hudLabel->setVisible(true);
    }
}

void applyDeathZoom(float scrollDeltaY) {
    auto& st = state();
    auto* pl = st.activePlayLayer;
    if (!pl || !st.isDead) return;
    if (!pl->m_player1 || !pl->m_player1->m_isDead) return;
    if (!settingEnabled("enabled")) return;

    if (!st.isInspecting) {
        enterInspectMode(pl);
    }

    float step = getZoomStep();
    float factor = (scrollDeltaY > 0.f) ? (1.0f + step) : (1.0f / (1.0f + step));
    // Solo zoom IN (minimo 1.0x: non puoi allargare la visuale oltre lo schermo normale!)
    st.targetZoom = std::clamp(st.targetZoom * factor, 1.0f, getMaxZoom());
}

void triggerRespawn() {
    auto& st = state();
    auto* pl = st.activePlayLayer;
    if (!pl) return;

    if (st.isInspecting) {
        restorePlayLayer(pl);
    }

    st.allowReset = true;
    pl->resetLevel();
}

} // namespace

// Hook principale su PlayLayer
class $modify(DeathCamPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) {
            return false;
        }

        auto& st = state();
        st.resetAll();
        st.activePlayLayer = this;
        st.savedScale = this->getScale();
        st.savedPos = this->getPosition();

        // Etichetta informativa discreta in basso (contro-scalata per restare sempre nitida)
        auto* label = CCLabelBMFont::create("", "chatFont.fnt");
        label->setZOrder(9999);
        label->setVisible(false);
        this->addChild(label);
        st.hudLabel = label;

        return true;
    }

    void onQuit() {
        auto& st = state();
        if (st.isInspecting) {
            restorePlayLayer(this);
        }
        st.resetAll();
        st.activePlayLayer = nullptr;
        st.hudLabel = nullptr;
        PlayLayer::onQuit();
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        auto& st = state();
        if (!settingEnabled("enabled") || !player || player != m_player1) {
            PlayLayer::destroyPlayer(player, object);
            return;
        }

        // Ignora il check anti-cheat interno di Geometry Dash all'avvio del livello!
        if (object == m_anticheatSpike) {
            PlayLayer::destroyPlayer(player, object);
            return;
        }

        bool wasPlayerDead = player->m_isDead;
        bool wasOurDead = st.isDead;

        PlayLayer::destroyPlayer(player, object);

        // Entra in DeathCam solo se il giocatore è davvero morto
        if (wasPlayerDead || !player->m_isDead || wasOurDead) return;

        // Salva il punto esatto sullo schermo dove si trova l'icona al frame di morte
        // Usiamo convertToWorldSpace così funziona con QUALSIASI camera trigger di GD 2.2!
        auto winSize = CCDirector::sharedDirector()->getWinSize();
        if (player->getParent()) {
            st.deathScreenPos = player->getParent()->convertToWorldSpace(player->getPosition());
        } else {
            st.deathScreenPos = ccp(winSize.width * 0.5f, winSize.height * 0.5f);
        }

        st.isDead = true;
        st.allowReset = false;
        st.deathPercent = this->getCurrentPercent();

        // Mantieni visibile la tua icona reale sul frame esatto in cui sei morto
        player->setVisible(true);

        if (settingEnabled("auto-pause-on-death")) {
            enterInspectMode(this);
        }
    }

    void resetLevel() {
        auto& st = state();
        if (st.isInspecting && !st.allowReset && m_player1 && m_player1->m_isDead) {
            // Blocca il respawn automatico mentre stai zoomando sul frame di morte
            return;
        }

        if (st.isInspecting) {
            restorePlayLayer(this);
        }

        st.resetAll();
        PlayLayer::resetLevel();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        auto& st = state();
        if (!settingEnabled("enabled")) return;

        // Fail-safe: se il livello è ripartito e sei vivo, ripristina subito PlayLayer
        if (st.isDead && m_player1 && !m_player1->m_isDead) {
            if (st.isInspecting) {
                restorePlayLayer(this);
            }
            st.resetAll();
            return;
        }

        if (st.isInspecting && m_player1) {
            // Mantieni l'icona visibile sul frame di morte
            m_player1->setVisible(true);

            // Interpolazione fluida dello zoom (sempre >= 1.0x, mai allargamento!)
            float blend = std::min(1.0f, dt * 18.0f);
            st.currentZoom += (st.targetZoom - st.currentZoom) * blend;
            if (st.currentZoom < 1.0f) st.currentZoom = 1.0f;

            float z = st.currentZoom;
            auto winSize = CCDirector::sharedDirector()->getWinSize();
            CCPoint screenCenter = ccp(winSize.width * 0.5f, winSize.height * 0.5f);

            // Zoom dell'INTERO PlayLayer (sfondo, pavimento, ostacoli, icona E tutte le hitbox di gioco/Eclipse insieme!)
            // PlayLayer ha ignoreAnchorPointForPosition=true, quindi scala rispetto a (0,0)
            float t = std::clamp((z - 1.0f) / 0.5f, 0.0f, 1.0f);
            CCPoint targetScreen = ccp(
                st.deathScreenPos.x + (screenCenter.x - st.deathScreenPos.x) * t,
                st.deathScreenPos.y + (screenCenter.y - st.deathScreenPos.y) * t
            );
            CCPoint newPos = ccp(
                st.savedPos.x + (targetScreen.x - st.deathScreenPos.x * z),
                st.savedPos.y + (targetScreen.y - st.deathScreenPos.y * z)
            );

            // Impedisce qualsiasi bordo vuoto attorno allo schermo (mantiene sempre TUTTO il gioco pieno)
            float minX = winSize.width * (1.0f - z);
            float minY = winSize.height * (1.0f - z);
            newPos.x = std::clamp(newPos.x, st.savedPos.x + minX, st.savedPos.x);
            newPos.y = std::clamp(newPos.y, st.savedPos.y + minY, st.savedPos.y);

            this->setScale(st.savedScale * z);
            this->setPosition(newPos);

            // Mantieni l'etichetta in basso fissa e nitida sullo schermo a qualunque zoom
            if (st.hudLabel) {
                auto text = fmt::format(
                    "Morte {:.1f}%  |  Zoom {:.2f}x  |  Rotellina: Zoom  |  R: Respawn",
                    st.deathPercent,
                    z
                );
                st.hudLabel->setString(text.c_str());
                float inv = 1.0f / (st.savedScale * z);
                st.hudLabel->setScale(0.72f * inv);
                st.hudLabel->setPosition(ccp(
                    (screenCenter.x - newPos.x) * inv,
                    (20.f - newPos.y) * inv
                ));
                st.hudLabel->setVisible(true);
            }
        }
    }
};

#ifdef GEODE_IS_DESKTOP
// Solo rotellina del mouse su Windows e macOS per zoomare sull'intero frame di morte (comprese hitbox!)
class $modify(DeathCamMouse, CCMouseDispatcher) {
    bool dispatchScrollMSG(float y, float x) {
        auto& st = state();
        if (st.activePlayLayer && st.isDead && st.activePlayLayer->m_player1 && st.activePlayLayer->m_player1->m_isDead && settingEnabled("enabled")) {
            applyDeathZoom(y);
            return true;
        }
        return CCMouseDispatcher::dispatchScrollMSG(y, x);
    }
};
#endif

// Solo tasto Respawn (R / Invio) — nessun movimento su/giù o laterale
class $modify(DeathCamKeyboard, CCKeyboardDispatcher) {
    bool dispatchKeyboardMSG(enumKeyCodes key, bool down, bool repeat, double timestamp) {
        auto& st = state();
        if (st.activePlayLayer && st.isDead && st.activePlayLayer->m_player1 && st.activePlayLayer->m_player1->m_isDead && settingEnabled("enabled")) {
            if (down && !repeat && (key == KEY_R || key == KEY_Enter)) {
                triggerRespawn();
                return true;
            }
        }
        return CCKeyboardDispatcher::dispatchKeyboardMSG(key, down, repeat, timestamp);
    }
};
