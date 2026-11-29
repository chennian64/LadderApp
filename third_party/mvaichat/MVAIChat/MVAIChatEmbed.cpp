#include "MVAIChatEmbed.h"
#include "AIChatDialog.h"
#include "AIConfigManager.h"
#include "Config.hpp"
#include "SvgLoader.hpp"
#include "UserManager.h"
#include <QDir>
#include <QWidget>

MVAIChatPanelHost::MVAIChatPanelHost(QObject* parent)
    : QObject(parent)
{
}

MVAIChatPanelHost::~MVAIChatPanelHost()
{
    shutdown();
}

void MVAIChatPanelHost::setHostToolEngine(IHostToolEngine* engine)
{
    m_hostEngine = engine;
    if (m_dlg) {
        m_dlg->setHostToolEngine(engine);
    }
}

QWidget* MVAIChatPanelHost::createEmbeddedWidget(QWidget* parent, const QString& langContext)
{
    if (m_embeddedWidget) {
        return m_embeddedWidget;
    }

    // 确保有默认本地用户配置（嵌入式 IDE 不走独立多用户登录页）
    UserManager::instance()->migrateIfNeeded();
    if (Configuration::activeUser().isEmpty()) {
        QString user = UserManager::instance()->autoLoginUser();
        if (user.isEmpty()) user = QStringLiteral("admin");
        Configuration::setActiveUser(user);
    }

    if (!m_dlg) {
        m_dlg = new AIChatDialog(this);
        connect(m_dlg, &AIChatDialog::insertCodeRequested,
                this, &MVAIChatPanelHost::insertCodeRequested);
    }
    if (m_hostEngine) {
        m_dlg->setHostToolEngine(m_hostEngine);
    }

    m_embeddedWidget = m_dlg->createEmbeddedWidget(parent, langContext, AIChatDialog::FromEditor);
    return m_embeddedWidget;
}

void MVAIChatPanelHost::setProjectDir(const QString& dir)
{
    if (dir.isEmpty()) return;
    Configuration("textEditor", true).set("projectDir", dir);
    if (m_dlg) {
        m_dlg->setEmbeddedProjectDir(dir);
    }
}

void MVAIChatPanelHost::setDarkTheme(bool dark)
{
    Configuration("textEditor", true).set("aiChatDarkTheme", dark ? QStringLiteral("true") : QStringLiteral("false"));
    SVGLoader::setSystemColor(AIShellTheme::iconColor(dark));
    if (m_dlg) {
        m_dlg->applyEmbeddedTheme(dark);
    }
}

void MVAIChatPanelHost::shutdown()
{
    m_hostEngine = nullptr;
    if (m_dlg) {
        m_dlg->setHostToolEngine(nullptr);
        m_dlg->shutdownEmbedded();
    }
}
