#pragma once
// Git 版本控制集成面板（对齐 CODESYS 版本控制集成，盘点文档 §4.1）：
//   · 零第三方库依赖，通过 QProcess 调用本机 git CLI（UTF-8，core.quotepath=false）；
//   · 支持检测仓库根目录与当前分支、初始化仓库（git init）、变更清单（status）、
//     选中文件差异预览（diff）、暂存/全部暂存/取消暂存、本地提交（commit）与
//     提交历史查看（log / show --stat）；
//   · 纯函数解析器 ParseGitStatusPorcelain / ParseGitLogLines 便于单元测试与自检。
#include <QDialog>
#include <QString>
#include <QStringList>
#include <QVector>

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;

struct GitStatusEntry {
    QString xy;     // 2 字符 porcelain 状态码（例如 " M"、"A "、"??"）
    QString path;   // 相对仓库根目录的路径
};

struct GitLogEntry {
    QString shortHash;
    QString date;
    QString author;
    QString subject;
};

struct GitRunResult {
    bool ok = false;
    int exitCode = -1;
    QString stdoutText;
    QString stderrText;
};

// 纯函数解析器
QVector<GitStatusEntry> ParseGitStatusPorcelain(const QString& text);
QVector<GitLogEntry> ParseGitLogLines(const QString& text);

// 执行本机 git 命令（自动附带 -c core.quotepath=false）
GitRunResult RunGitCommand(const QString& workDir, const QStringList& args,
                           int timeoutMs = 8000);
QString FindGitRepoRoot(const QString& startDir);
QString GitCurrentBranch(const QString& repoDir);

class GitControlDialog : public QDialog
{
    Q_OBJECT
public:
    explicit GitControlDialog(const QString& workDir, QWidget* parent = nullptr);

    void RefreshAll();
    const QString& RepoRoot() const { return m_repoRoot; }

private:
    void initRepository();
    void stageSelected();
    void stageAll();
    void unstageSelected();
    void commitStaged();
    void showStatusDiff(int row);
    void showLogDetail(int row);

    QString m_workDir;
    QString m_repoRoot;
    QVector<GitStatusEntry> m_status;
    QVector<GitLogEntry> m_logs;

    QLabel* m_repoLabel{nullptr};
    QPushButton* m_initBtn{nullptr};
    QPushButton* m_refreshBtn{nullptr};
    QPushButton* m_stageBtn{nullptr};
    QPushButton* m_stageAllBtn{nullptr};
    QPushButton* m_unstageBtn{nullptr};
    QLineEdit* m_commitMsg{nullptr};
    QPushButton* m_commitBtn{nullptr};
    QTableWidget* m_statusTable{nullptr};
    QTableWidget* m_logTable{nullptr};
    QPlainTextEdit* m_diffView{nullptr};
};
