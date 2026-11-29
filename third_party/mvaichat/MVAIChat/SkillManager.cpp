#include "SkillManager.h"
#include "BotRegistry.h"
#include <QFile>
#include <QDir>
#include <QJsonDocument>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QRegularExpression>
#include <QDirIterator>

SkillManager::SkillManager(QObject* parent)
    : QObject(parent)
{
    m_persistDir = resolvePersistPath();
}

QString SkillManager::resolvePersistPath() const
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    return base + QStringLiteral("/skills");
}

bool SkillManager::installFromLocal(const QString& dirPath, QString& errorOut)
{
    QString defFile = QDir(dirPath).filePath(QStringLiteral("skill.json"));
    bool ok = false;
    if(!QFile::exists(defFile)){
        QString skillMd = QDir(dirPath).filePath(QStringLiteral("SKILL.md"));
        if(QFile::exists(skillMd))
            ok = installFromSkillMd(skillMd, errorOut);
        else
            errorOut = QStringLiteral("No skill.json or SKILL.md found in: ") + dirPath;
    } else {
        ok = installFromDefFile(defFile, errorOut);
    }
    if (!ok) {
        emit skillInstallFailed(errorOut);
        return false;
    }

    // copy all skill assets to persistent directory
    const SkillDef installed = m_skills.last();
    removeSkillAssets(installed.name);
    if (!copySkillAssets(dirPath, installed.name, errorOut)) {
        m_skills.removeLast();
        persist();
        emit skillInstallFailed(errorOut);
        return false;
    }
    m_skills.last().sourcePath = skillAssetsPath(installed.name);
    persist();
    return true;
}

bool SkillManager::installFromRemote(const QString& gitUrl, QString& errorOut, const QString& subpath)
{
    if (!gitUrl.startsWith(QStringLiteral("https://"))) {
        errorOut = QStringLiteral("Only HTTPS Git URLs are supported");
        emit skillInstallFailed(errorOut);
        return false;
    }

    QTemporaryDir tmpDir;
    if (!tmpDir.isValid()) {
        errorOut = QStringLiteral("Failed to create temporary directory");
        emit skillInstallFailed(errorOut);
        return false;
    }

    QProcess git;
    git.setWorkingDirectory(tmpDir.path());
    // --depth=1 浅克隆：节省带宽和时间，技能仓库通常不需要历史
    git.start(QStringLiteral("git"),
              {QStringLiteral("clone"), QStringLiteral("--depth=1"), gitUrl, QStringLiteral(".")});
    if (!git.waitForFinished(60000)) {
        errorOut = QStringLiteral("Git clone timed out");
        emit skillInstallFailed(errorOut);
        return false;
    }
    if (git.exitCode() != 0) {
        errorOut = QStringLiteral("Git clone failed: ") + git.readAllStandardError();
        emit skillInstallFailed(errorOut);
        return false;
    }

    // 计算实际要安装的目录：subpath 优先 → 自动定位 → 仓库根
    QString installDir = locateSkillDir(tmpDir.path(), subpath);
    if (installDir.isEmpty()) {
        errorOut = subpath.isEmpty()
            ? QStringLiteral("No SKILL.md or skill.json found in repository")
            : QStringLiteral("Could not locate skill '") + subpath + QStringLiteral("' in repository");
        emit skillInstallFailed(errorOut);
        return false;
    }

    return installFromLocal(installDir, errorOut);
}

// 在 clone 出来的仓库里定位真正含 SKILL.md / skill.json 的目录：
//   1. 优先尝试给定 subpath（精确匹配 / 头部追加 'skills/'）
//   2. 否则 BFS 搜索整棵树（限深度 4），找名称匹配 subpath 末段 + 含 SKILL.md/skill.json 的目录
//   3. 都找不到时：若仓库根本身就含 SKILL.md/skill.json，则用根；否则返回空字符串
// ponytail: 目录数极少（技能仓库通常 <100 项），BFS O(n) 即可，不上索引。
QString SkillManager::locateSkillDir(const QString& repoRoot, const QString& subpath) const
{
    auto hasManifest = [](const QString& dir) {
        return QFile::exists(dir + QStringLiteral("/SKILL.md"))
            || QFile::exists(dir + QStringLiteral("/skill.json"));
    };

    // 规范化 subpath
    QString clean = subpath;
    clean.replace(QLatin1Char('\\'), QLatin1Char('/'));
    while (clean.startsWith(QLatin1Char('/'))) clean.remove(0, 1);
    while (clean.endsWith(QLatin1Char('/'))) clean.chop(1);
    if (clean.contains(QStringLiteral(".."))) clean.clear(); // 越权禁止

    // 1. 精确路径
    if (!clean.isEmpty()) {
        QString candidate = repoRoot + QStringLiteral("/") + clean;
        if (hasManifest(candidate)) return candidate;

        // 1.5 常见外层包装：VoltAgent 等仓库习惯把技能放进 skills/<name>/
        QString wrapped = repoRoot + QStringLiteral("/skills/") + clean;
        if (hasManifest(wrapped)) return wrapped;
    }

    // 2. BFS 搜索：找名为 subpath 末段 且含 manifest 的目录
    QString target = clean;
    int slashPos = target.lastIndexOf(QLatin1Char('/'));
    if (slashPos >= 0) target = target.mid(slashPos + 1);

    QStringList queue;
    queue.append(repoRoot);
    int curDepth = 0;
    int curLayerEnd = 1; // 每层结束位置
    int processed = 0;
    const int MAX_DEPTH = 4;
    const int MAX_DIRS = 500; // 防止意外巨型仓库扫穿
    while (!queue.isEmpty() && processed < MAX_DIRS) {
        QString cur = queue.takeFirst();
        processed++;
        QDir d(cur);
        const auto entries = d.entryInfoList(
            QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks);
        for (const auto& info : entries) {
            const QString name = info.fileName();
            if (name.startsWith(QLatin1Char('.'))) continue;       // skip .git/.github
            if (name == QStringLiteral("node_modules")) continue;
            // 命中：name == target 末段 + 含 manifest
            if (!target.isEmpty() && name == target && hasManifest(info.absoluteFilePath())) {
                return info.absoluteFilePath();
            }
            if (curDepth + 1 < MAX_DEPTH) queue.append(info.absoluteFilePath());
        }
        if (--curLayerEnd <= 0) {
            curDepth++;
            curLayerEnd = queue.size();
        }
    }

    // 3. 仓库根本身含 manifest？
    if (subpath.isEmpty() && hasManifest(repoRoot)) return repoRoot;

    return QString();
}

QString SkillManager::skillAssetsPath(const QString& skillName) const
{
    return m_persistDir + QStringLiteral("/") + skillName;
}

bool SkillManager::copySkillAssets(const QString& sourceDir, const QString& skillName, QString& errorOut)
{
    QString dest = skillAssetsPath(skillName);
    QDir().mkpath(dest);
    QDirIterator it(sourceDir, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
    while (it.hasNext()) {
        it.next();
        QString srcPath = it.filePath();
        QString relPath = it.fileName();
        QString destPath = dest + QStringLiteral("/") + relPath;
        if (it.fileInfo().isDir()) {
            QDir().mkpath(destPath);
            // recursive copy for subdirectories
            QDirIterator subIt(srcPath, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
            while (subIt.hasNext()) {
                subIt.next();
                QString subSrc = subIt.filePath();
                QString subRel = subIt.filePath().mid(sourceDir.length() + 1);
                QString subDest = dest + QStringLiteral("/") + subRel;
                QDir().mkpath(QFileInfo(subDest).absolutePath());
                if (!QFile::copy(subSrc, subDest)) {
                    errorOut = QStringLiteral("Failed to copy asset: ") + subSrc;
                    return false;
                }
            }
        } else {
            QFile::remove(destPath); // overwrite if exists
            if (!QFile::copy(srcPath, destPath)) {
                errorOut = QStringLiteral("Failed to copy asset: ") + srcPath;
                return false;
            }
        }
    }
    return true;
}

void SkillManager::removeSkillAssets(const QString& skillName)
{
    QString dir = skillAssetsPath(skillName);
    QDir d(dir);
    if (d.exists()) d.removeRecursively();
}

bool SkillManager::installFromLocalSimple(const QString& dirPath)
{
    QString error;
    return installFromLocal(dirPath, error);
}

bool SkillManager::installFromRemoteSimple(const QString& gitUrl)
{
    QString error;
    return installFromRemote(gitUrl, error);
}

bool SkillManager::installFromRemoteSubpath(const QString& gitUrl, const QString& subpath)
{
    QString error;
    return installFromRemote(gitUrl, error, subpath);
}

bool SkillManager::installFromDefFile(const QString& defFilePath, QString& errorOut)
{
    QFile f(defFilePath);
    if (!f.open(QIODevice::ReadOnly)) {
        errorOut = QStringLiteral("Cannot open skill definition: ") + defFilePath;
        return false;
    }

    QJsonParseError parseErr;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &parseErr);
    if (parseErr.error != QJsonParseError::NoError) {
        errorOut = QStringLiteral("JSON parse error: ") + parseErr.errorString();
        return false;
    }

    bool ok = false;
    SkillDef def = SkillDef::fromJson(doc.object(), ok);
    if (!ok) {
        errorOut = QStringLiteral("Invalid skill definition");
        return false;
    }

    def.sourcePath = defFilePath;

    if (!validateSkillDef(def, errorOut))
        return false;

    m_skills.append(def);
    persist();
    emit skillInstalled(def.name);
    emit skillListChanged();
    return true;
}

bool SkillManager::validateSkillDef(const SkillDef& def, QString& errorOut) const
{
    if (!def.isValid()) {
        errorOut = QStringLiteral("Skill validation failed: name or description invalid");
        return false;
    }
    if (isNameConflict(def.name)) {
        errorOut = QStringLiteral("Name conflict: '") + def.name + QStringLiteral("' already exists");
        return false;
    }
    return true;
}

bool SkillManager::uninstall(const QString& name)
{
    for (int i = 0; i < m_skills.size(); ++i) {
        if (m_skills[i].name == name) {
            m_skills.removeAt(i);
            persist();
            removeSkillAssets(name);
            emit skillUninstalled(name);
            emit skillListChanged();
            return true;
        }
    }
    return false;
}

bool SkillManager::setEnabled(const QString& name, bool enabled)
{
    for (auto& s : m_skills) {
        if (s.name == name) {
            s.enabled = enabled;
            persist();
            emit skillEnabledChanged(name, enabled);
            emit skillListChanged();
            return true;
        }
    }
    return false;
}

bool SkillManager::saveSkillFromContent(const QString& name, const QString& description,
                                        const QString& content, QString& errorOut)
{
    SkillDef def;
    def.name = name.trimmed();
    def.description = description.trimmed();
    def.extraPrompt = content.trimmed();
    def.enabled = true;
    if (!def.isValid()) {
        errorOut = QStringLiteral("Skill validation failed: name must be 1-64 chars [A-Za-z0-9_-] "
                                  "and description 1-2048 chars");
        return false;
    }
    // Name conflict is only fatal for a *new* name; an existing skill of that name is updated.
    if (findSkill(def.name).name != def.name && isNameConflict(def.name)) {
        errorOut = QStringLiteral("Name conflict: '") + def.name
            + QStringLiteral("' is already used by an agent");
        return false;
    }

    const QString dir = skillAssetsPath(def.name);
    if (!QDir().mkpath(dir)) {
        errorOut = QStringLiteral("Cannot create skill directory: ") + dir;
        return false;
    }
    const QString mdPath = dir + QStringLiteral("/SKILL.md");
    QString md;
    md += QStringLiteral("---\n");
    md += QStringLiteral("name: ") + def.name + QStringLiteral("\n");
    md += QStringLiteral("description: ") + def.description + QStringLiteral("\n");
    md += QStringLiteral("---\n\n");
    md += def.extraPrompt + QStringLiteral("\n");
    QFile f(mdPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        errorOut = QStringLiteral("Cannot write SKILL.md: ") + mdPath;
        return false;
    }
    f.write(md.toUtf8());
    f.close();

    def.sourcePath = dir;
    bool replaced = false;
    for (auto& s : m_skills) {
        if (s.name == def.name) { s = def; replaced = true; break; }
    }
    if (!replaced)
        m_skills.append(def);
    persist();
    emit skillInstalled(def.name);
    emit skillListChanged();
    return true;
}

QList<SkillDef> SkillManager::installedSkills() const
{
    return m_skills;
}
QJsonArray SkillManager::installedSkillsJson() const
{
    QJsonArray arr;
    for (const auto& s : m_skills)
        arr.append(s.toJson());
    return arr;
}

QStringList SkillManager::enabledSkillNames() const
{
    QStringList names;
    for (const auto& s : m_skills) {
        if (s.enabled) names.append(s.name);
    }
    return names;
}

QStringList SkillManager::enabledSkillNames(const QString& botId) const
{
    bool configured = false;
    const QStringList override = botSkillOverride(botId, &configured);
    if (!configured) return enabledSkillNames();
    // 覆盖表按"已安装"过滤（写入口也过滤，这里再兜一次：技能可能已被卸载）：
    // 卸载后的残留名字不该让该 bot 少一个能用的技能之外还产生任何效果。
    QStringList names;
    names.reserve(override.size());
    for (const QString& name : override) {
        if (findSkill(name).isValid())
            names.append(name);
    }
    return names;
}

QStringList SkillManager::botSkillOverride(const QString& botId, bool* configured) const
{
    return BotRegistry::readBotCapabilityOverride(botId, QStringLiteral("skills.json"), configured);
}

bool SkillManager::setBotSkillOverride(const QString& botId, const QStringList& enabled)
{
    QStringList filtered;
    filtered.reserve(enabled.size());
    for (const QString& name : enabled) {
        if (name.isEmpty() || filtered.contains(name)) continue;
        if (!findSkill(name).isValid()) continue;   // 只接受已安装的技能名
        filtered.append(name);
    }
    const bool ok = BotRegistry::writeBotCapabilityOverride(botId, QStringLiteral("skills.json"), filtered);
    if (ok) Q_EMIT skillListChanged();   // 复用既有信号：前端 BotDetails 分区刷新
    return ok;
}

bool SkillManager::clearBotSkillOverride(const QString& botId)
{
    const bool ok = BotRegistry::clearBotCapabilityOverride(botId, QStringLiteral("skills.json"));
    if (ok) Q_EMIT skillListChanged();
    return ok;
}

QJsonObject SkillManager::botSkillOverrideJson(const QString& botId) const
{
    bool configured = false;
    const QStringList enabled = botSkillOverride(botId, &configured);
    QJsonObject o;
    o[QStringLiteral("configured")] = configured;
    o[QStringLiteral("enabled")] = QJsonArray::fromStringList(enabled);
    return o;
}

bool SkillManager::setBotSkillOverrideJson(const QString& botId, const QStringList& enabled)
{
    return setBotSkillOverride(botId, enabled);
}

bool SkillManager::clearBotSkillOverrideJson(const QString& botId)
{
    return clearBotSkillOverride(botId);
}

SkillDef SkillManager::findSkill(const QString& name) const
{
    for (const auto& s : m_skills) {
        if (s.name == name) return s;
    }
    return SkillDef();
}

bool SkillManager::isNameConflict(const QString& name) const
{
    for (const auto& s : m_skills) {
        if (s.name == name) return true;
    }
    if (m_agentNames.contains(name)) return true;
    return false;
}

void SkillManager::setAgentNames(const QStringList& names)
{
    m_agentNames = names;
}

void SkillManager::loadPersisted()
{
    m_skills.clear();
    QString path = m_persistDir + QStringLiteral("/skills.json");
    QFile f(path);
    if (!f.exists()) return;
    if (!f.open(QIODevice::ReadOnly)) return;

    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError) return;

    QJsonArray arr = doc.array();
    for (const auto& val : arr) {
        bool ok = false;
        SkillDef def = SkillDef::fromJson(val.toObject(), ok);
        if (ok) m_skills.append(def);
    }
}

void SkillManager::persist()
{
    QJsonArray arr;
    for (const auto& s : m_skills) {
        arr.append(s.toJson());
    }
    QDir().mkpath(m_persistDir);
    QString path = m_persistDir + QStringLiteral("/skills.json");
    atomicWrite(path, QJsonDocument(arr));
}

void SkillManager::atomicWrite(const QString& path, const QJsonDocument& doc)
{
    QString tmp = path + QStringLiteral(".tmp");
    QFile f(tmp);
    if (!f.open(QIODevice::WriteOnly)) return;
    f.write(doc.toJson(QJsonDocument::Compact));
    f.close();
    QFile::remove(path);
    if (!QFile::rename(tmp, path)) QFile::remove(tmp);  // rename 失败时清掉 .tmp 残留
}

bool SkillManager::installFromSkillMd(const QString& mdFilePath, QString& errorOut)
{
    QFile f(mdFilePath);
    if (!f.open(QIODevice::ReadOnly)) {
        errorOut = QStringLiteral("Cannot open SKILL.md: ") + mdFilePath;
        return false;
    }
    QString content = QString::fromUtf8(f.readAll());
    f.close();

    if (!content.startsWith(QStringLiteral("---"))) {
        errorOut = QStringLiteral("SKILL.md must start with YAML frontmatter (---)");
        return false;
    }

    int endPos = content.indexOf(QStringLiteral("\n---"), 3);
    if (endPos < 0) {
        errorOut = QStringLiteral("SKILL.md frontmatter not closed (missing ---)");
        return false;
    }

    QString frontmatter = content.mid(3, endPos - 3).trimmed();
    QString body = content.mid(endPos + 4).trimmed();

    SkillDef def;
    static QRegularExpression nameRe(QStringLiteral("^name:\\s*(.+)$"), QRegularExpression::MultilineOption);
    static QRegularExpression descRe(QStringLiteral("^description:\\s*(.+)$"), QRegularExpression::MultilineOption);

    auto nameMatch = nameRe.match(frontmatter);
    auto descMatch = descRe.match(frontmatter);

    if (!nameMatch.hasMatch()) {
        errorOut = QStringLiteral("SKILL.md frontmatter missing 'name' field");
        return false;
    }

    def.name = nameMatch.captured(1).trimmed();
    def.description = descMatch.hasMatch() ? descMatch.captured(1).trimmed() : QString();
    def.extraPrompt = body;
    def.enabled = true;
    def.sourcePath = mdFilePath;

    if (!validateSkillDef(def, errorOut))
        return false;

    m_skills.append(def);
    persist();
    emit skillInstalled(def.name);
    emit skillListChanged();
    return true;
}
