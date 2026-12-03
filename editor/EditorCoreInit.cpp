#include "EditorHostOptions.h"

#include <QDialog>
#include <QMessageBox>
#include <QString>
#include <QtGlobal>

#include "MDialog.h"
#include "export.h"

static void EnsureEditorQrcInitialized()
{
    Q_INIT_RESOURCE(editor);
}

namespace {

int EditorMessageBoxQt(char* msg, char* title, unsigned mFlags, unsigned iFlags)
{
    QMessageBox box(QMessageBox::Icon(int(iFlags)),
                    QString::fromUtf8(title != nullptr ? title : ""),
                    QString::fromUtf8(msg != nullptr ? msg : ""),
                    QMessageBox::StandardButtons(int(mFlags)));
    MDialog::ApplyChrome(&box);
    return box.exec();
}

void EditorLadderDialogChrome(void* dlg)
{
    MDialog::ApplyChrome(static_cast<QDialog*>(dlg));
}

} // namespace

namespace ladderapp {

void InitEditorCoreResources()
{
    static bool done = false;
    if (done) return;
    done = true;
    EnsureEditorQrcInitialized();
}

void InstallEditorLadderCallbacks(bool enableDialogChrome)
{
    SetMessageboxCallback(&EditorMessageBoxQt);
    SetDialogChromeCallback(enableDialogChrome ? &EditorLadderDialogChrome : nullptr);
}

} // namespace ladderapp
