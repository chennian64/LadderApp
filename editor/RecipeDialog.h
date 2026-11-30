#pragma once
// Recipe groups (CODESYS recipe definitions): a shared parameter list + value sets.
//
// Boundaries (minimal form):
//   - A group owns the parameter list (variable + optional comment); every recipe in
//     the group is a value set over those parameters. A recipe may leave a parameter
//     unset (empty cell / no value row) - writing then skips it.
//   - Recipe definitions are saved with the project and exchanged as a per-group
//     matrix CSV file (Excel opens it directly; empty cell = this recipe does not set
//     the variable). There is still no device-side recipe library and no automatic
//     changeover (that needs the real production-line workflow first).
//   - Values are stored as text and interpreted by the device on write: BOOL takes
//     TRUE/FALSE/0/1, numbers take decimal/16#/2#, a STRING variable takes the text
//     as-is (truncated to its declared capacity), and an ARRAY/STRUCT variable takes one
//     value per element (`[1, 2, 3]`, row-major).
//   - "Write only these rows": every row carries a check box; unchecked rows keep their
//     values in the recipe but are left out of this write (CODESYS' help suggests
//     deleting the other values to write a subset - filtering does not lose them).
//   - Writing is write-once (SetVars), not a force: if the program assigns the variable
//     again on the next scan it overwrites the value - a recipe hands out initial/setpoint
//     values, it does not pin the cell.
#include <QDialog>
#include <QJsonObject>
#include <QStringList>

#include "ladderapp/common/ProjectDoc.hpp"

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class DeviceManager;

class RecipeDialog : public QDialog
{
    Q_OBJECT
public:
    // device may be null (pure offline editing); the read/write buttons stay disabled
    // when there is no device.
    explicit RecipeDialog(const ladderapp::ProjectDoc& doc, DeviceManager* device,
                          QWidget* parent = nullptr, bool embedded = false);

    void Reload(const ladderapp::ProjectDoc& doc);
    int RecipeCount() const;   // value sets across all groups
    int GroupCount() const;
    // True when the table holds edits that did not pass validation (the project
    // still has the last valid version). Used by the host to avoid reloading
    // the page and silently discarding them.
    bool HasUnappliedEdits() const { return m_invalid; }

    // The payload for one recipe, built without any UI so the host can reuse it after a
    // download: the project's range policy is applied, `only` (empty = all) keeps just
    // those parameters, and each value text becomes the JSON value the device service
    // takes (number / bool / string / `[..]` array). `error` names the first value that
    // cannot be sent; `clamped` counts the values the policy limited.
    static bool BuildWritePayload(const ladderapp::RecipeGroup& group,
                                  const ladderapp::RecipeDef& recipe,
                                  ladderapp::RecipeRangePolicy policy,
                                  const std::vector<std::string>& only,
                                  QJsonObject* vars, QString* error, int* clamped);

signals:
    void recipesChanged(const ladderapp::RecipeConfig& cfg);

private:
    ladderapp::RecipeGroup* CurrentGroup();
    const ladderapp::RecipeGroup* CurrentGroup() const;
    void rebuild(const ladderapp::ProjectDoc& doc);
    void refreshGroupCombo(int select);
    void refreshRecipeCombo(int select);
    void loadGroup(int index);
    void loadRecipe(int index);
    void flushTable();
    void commit();
    void addGroup();
    void removeGroup();
    void renameGroup();
    void addRecipe();
    void removeRecipe();
    void renameRecipe();
    void addParam();
    void removeParam();
    void renameParam();
    void importCsv();
    void exportCsv();
    void readCurrentValues();
    void writeToDevice();
    void setStatus(const QString& text, bool error);

    ladderapp::RecipeConfig m_cfg;
    int m_currentGroup{-1};
    int m_current{-1};          // recipe index inside the current group
    bool m_loading{false};
    bool m_invalid{false};
    QStringList m_candidates;   // variable name candidates (parameter prefill / completion)

    QComboBox* m_groups{nullptr};
    QPushButton* m_addGroup{nullptr};
    QPushButton* m_delGroup{nullptr};
    QPushButton* m_renameGroup{nullptr};
    QComboBox* m_rangePolicy{nullptr};
    QCheckBox* m_autoActivate{nullptr};
    // 组级 Recipe Manager 设置控件（对齐 §2.4）
    QLineEdit* m_groupStoragePath{nullptr};
    QLineEdit* m_groupFileExt{nullptr};
    QCheckBox* m_groupAutoSave{nullptr};
    QCheckBox* m_groupOverwrite{nullptr};
    QComboBox* m_recipes{nullptr};
    QPushButton* m_addRecipe{nullptr};
    QPushButton* m_delRecipe{nullptr};
    QPushButton* m_renameRecipe{nullptr};
    QLabel* m_comment{nullptr};
    QTableWidget* m_values{nullptr};
    QLabel* m_status{nullptr};
    DeviceManager* m_device{nullptr};
};
