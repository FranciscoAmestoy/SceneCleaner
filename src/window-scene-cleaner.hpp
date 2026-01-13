/*
 * Scene Cleaner Window Header
 * Defines the main UI dialog for source-to-scene mapping.
 */

#pragma once

#include <QDialog>
#include <QTreeWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QSplitter>
#include <QListWidget>
#include <QCheckBox>
#include <QGroupBox>
#include <QMessageBox>
#include <QIcon>
#include <QPixmap>
#include <QPainter>
#include <QBrush>
#include <map>
#include <vector>
#include <string>
#include <set>

#include <obs.h>
#include <obs-frontend-api.h>

// Represents a pending change to apply on Save
struct PendingChange {
    std::string sourceName;
    std::string sceneName;
    bool addToScene;  // true = add, false = remove
};

class SceneCleanerWindow : public QDialog {
    Q_OBJECT

public:
    explicit SceneCleanerWindow(QWidget *parent = nullptr);
    ~SceneCleanerWindow();
    
    // Public method to refresh and show
    void RefreshAndShow();

private slots:
    void RefreshData();
    void OnSourceSelected();
    void OnSceneCheckChanged(int state);
    void DeleteSelectedSource();
    void OnSave();
    void OnCancel();

private:
    void SetupUI();
    void PopulateSources();
    void PopulateScenesForSource(const std::string &sourceName);
    void ClearSceneList();
    void ApplyPendingChanges();
    void DiscardPendingChanges();
    QIcon GetSourceIcon(obs_source_t *source);
    QIcon TintIcon(const QIcon &icon, const QColor &color);
    void UpdateSourceListItem(const std::string &sourceName);
    void UpdateAllSourceItems();
    int GetEffectiveSceneCount(const std::string &sourceName);
    std::set<std::string> GetOrphanedSources();

    // UI Elements
    QListWidget *sourceList;
    QListWidget *sceneList;
    QPushButton *refreshButton;
    QPushButton *deleteButton;
    QPushButton *cancelButton;
    QPushButton *saveButton;
    QLabel *statusLabel;
    QLabel *footerLabel;

    // Data: source name -> list of scene names (original state)
    std::map<std::string, std::vector<std::string>> sourceToScenes;
    
    // Original state snapshot for Cancel functionality
    std::map<std::string, std::set<std::string>> originalState;
    
    // Pending changes to apply on Save
    std::vector<PendingChange> pendingChanges;
    
    // Sources marked for global deletion
    std::set<std::string> pendingDeletions;
};
