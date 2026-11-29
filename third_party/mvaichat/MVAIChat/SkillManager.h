#ifndef SKILLMANAGER_H
#define SKILLMANAGER_H
#include <QObject>
#include <QList>
#include <QString>
#include <QJsonArray>
#include "SkillDef.h"
#include "MVAIChat_global.h"

class MVAICHAT_EXPORT SkillManager : public QObject {
    Q_OBJECT
public:
    explicit SkillManager(QObject* parent = nullptr);

    bool installFromLocal(const QString& dirPath, QString& errorOut);
    bool installFromRemote(const QString& gitUrl, QString& errorOut, const QString& subpath = QString());
    Q_INVOKABLE bool installFromLocalSimple(const QString& dirPath);
    Q_INVOKABLE bool installFromRemoteSimple(const QString& gitUrl);
    // monorepo 子目录安装：clone 后只取 <subpath> 下的 SKILL.md / skill.json
    Q_INVOKABLE bool installFromRemoteSubpath(const QString& gitUrl, const QString& subpath);
    Q_INVOKABLE bool uninstall(const QString& name);
    Q_INVOKABLE bool setEnabled(const QString& name, bool enabled);

    /// Create or update a skill from inline content (Personal Agent · capability tools).
    /// Writes <persistDir>/<name>/SKILL.md (frontmatter name/description + body=content) and
    /// replaces any existing skill of that name. Name/description validated like an install.
    /// Returns false with a reason in errorOut on failure.
    bool saveSkillFromContent(const QString& name, const QString& description,
                              const QString& content, QString& errorOut);

    QList<SkillDef> installedSkills() const;
    Q_INVOKABLE QJsonArray installedSkillsJson() const;
    QStringList enabledSkillNames() const;
    SkillDef findSkill(const QString& name) const;
    bool isNameConflict(const QString& name) const;

    // ── Per-bot 覆盖（Personal Agent · Phase 3 §5）──────────────────────
    /// 该 bot 会话实际生效的技能名：有覆盖表用覆盖表（与已安装技能取交集），
    /// 无覆盖表回落全局集。空 botId = 不启用 per-bot 覆盖（等价全局）。
    /// 覆盖表是**替换**语义：全局关掉的技能，写在表里对该 bot 依然生效（用户显式选择）。
    QStringList enabledSkillNames(const QString& botId) const;
    /// 读覆盖表：configured=false → 该 bot 未配置（跟随全局）。
    QStringList botSkillOverride(const QString& botId, bool* configured = nullptr) const;
    /// 写覆盖表（落 <userDataRoot>/bots/<id>/skills.json）。入参会按已安装技能名过滤：
    /// 拼错/已卸载的名字不落盘，避免"配了但静默无效"。空列表 = 显式全关。
    bool setBotSkillOverride(const QString& botId, const QStringList& enabled);
    /// 删除覆盖表 → 回到跟随全局。
    bool clearBotSkillOverride(const QString& botId);
    /// QWebChannel 桥接形式：{"configured":bool, "enabled":["a","b"]}。
    /// 单独一套是因为 out 参数（bool*）不能出现在 Q_INVOKABLE 签名里。
    Q_INVOKABLE QJsonObject botSkillOverrideJson(const QString& botId) const;
    Q_INVOKABLE bool setBotSkillOverrideJson(const QString& botId, const QStringList& enabled);
    Q_INVOKABLE bool clearBotSkillOverrideJson(const QString& botId);

    void loadPersisted();
    void persist();

    void setAgentNames(const QStringList& names);

Q_SIGNALS:
    void skillInstalled(const QString& name);
    void skillUninstalled(const QString& name);
    void skillEnabledChanged(const QString& name, bool enabled);
    void skillListChanged();
    void skillInstallFailed(const QString& error);

private:
    QList<SkillDef> m_skills;
    QString m_persistDir;
    QStringList m_agentNames;

    bool installFromDefFile(const QString& defFilePath, QString& errorOut);
    bool installFromSkillMd(const QString& mdFilePath, QString& errorOut);
    bool validateSkillDef(const SkillDef& def, QString& errorOut) const;
    QString resolvePersistPath() const;
    QString skillAssetsPath(const QString& skillName) const;
    bool copySkillAssets(const QString& sourceDir, const QString& skillName, QString& errorOut);
    void removeSkillAssets(const QString& skillName);
    void atomicWrite(const QString& path, const QJsonDocument& doc);
    // 定位 clone 出来的仓库里真正含 SKILL.md / skill.json 的目录
    QString locateSkillDir(const QString& repoRoot, const QString& subpath) const;
};
#endif
