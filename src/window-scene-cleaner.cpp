/*
 * Scene Cleaner Window Implementation
 * Provides functionality to view and manage source-to-scene mappings.
 */

#include "window-scene-cleaner.hpp"
#include <QDesktopServices>
#include <QUrl>
#include <algorithm>

SceneCleanerWindow::SceneCleanerWindow(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("Scene Cleaner");
    setMinimumSize(700, 500);
    setAttribute(Qt::WA_DeleteOnClose, false);

    SetupUI();
}

SceneCleanerWindow::~SceneCleanerWindow()
{
}

void SceneCleanerWindow::RefreshAndShow()
{
    RefreshData();
    show();
    raise();
    activateWindow();
}

void SceneCleanerWindow::SetupUI()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    // Top: Refresh and status
    QHBoxLayout *topBar = new QHBoxLayout();
    refreshButton = new QPushButton("Refresh");
    statusLabel = new QLabel("Select a source to see which scenes it appears in.");
    topBar->addWidget(refreshButton);
    topBar->addWidget(statusLabel, 1);
    mainLayout->addLayout(topBar);

    // Splitter for source list and scene list
    QSplitter *splitter = new QSplitter(Qt::Horizontal, this);

    // Left: Source list
    QGroupBox *sourceGroup = new QGroupBox("Sources");
    QVBoxLayout *sourceLayout = new QVBoxLayout(sourceGroup);
    sourceList = new QListWidget();
    sourceLayout->addWidget(sourceList);
    splitter->addWidget(sourceGroup);

    // Right: Scene list with checkboxes
    QGroupBox *sceneGroup = new QGroupBox("Scenes Containing Source");
    QVBoxLayout *sceneLayout = new QVBoxLayout(sceneGroup);
    sceneList = new QListWidget();
    sceneLayout->addWidget(sceneList);
    splitter->addWidget(sceneGroup);

    splitter->setSizes({300, 400});
    mainLayout->addWidget(splitter, 1);

    // Bottom bar: Delete (left), Footer (center), Cancel/Save (right)
    QHBoxLayout *bottomBar = new QHBoxLayout();
    
    // Delete button on the left
    deleteButton = new QPushButton("Delete Source Globally");
    deleteButton->setEnabled(false);
    bottomBar->addWidget(deleteButton);
    
    // Footer label with only FlyC0De as hyperlink
    footerLabel = new QLabel();
    footerLabel->setText("Made by <a href='https://bio.link/flyc0de' style='color: #ff69b4;'>FLyC0De</a> with love 💖");
    footerLabel->setOpenExternalLinks(true);
    footerLabel->setAlignment(Qt::AlignCenter);
    bottomBar->addWidget(footerLabel, 1);
    
    // Cancel and Save buttons on the right
    cancelButton = new QPushButton("Cancel");
    saveButton = new QPushButton("Save");
    bottomBar->addWidget(cancelButton);
    bottomBar->addWidget(saveButton);
    
    mainLayout->addLayout(bottomBar);

    // Connections
    connect(refreshButton, &QPushButton::clicked, this, &SceneCleanerWindow::RefreshData);
    connect(sourceList, &QListWidget::itemSelectionChanged, this, &SceneCleanerWindow::OnSourceSelected);
    connect(deleteButton, &QPushButton::clicked, this, &SceneCleanerWindow::DeleteSelectedSource);
    connect(cancelButton, &QPushButton::clicked, this, &SceneCleanerWindow::OnCancel);
    connect(saveButton, &QPushButton::clicked, this, &SceneCleanerWindow::OnSave);
}

// Get icon for source type
QIcon SceneCleanerWindow::GetSourceIcon(obs_source_t *source)
{
    if (!source)
        return QIcon();
    
    const char *id = obs_source_get_id(source);
    if (!id)
        return QIcon();
    
    QString iconPath;
    QString sourceId = QString::fromUtf8(id);
    
    // Map common source types to theme icons
    if (sourceId.contains("image") || sourceId == "image_source") {
        iconPath = ":/res/images/sources/image.svg";
    } else if (sourceId.contains("color") || sourceId == "color_source" || sourceId == "color_source_v3") {
        iconPath = ":/res/images/sources/brush.svg";
    } else if (sourceId.contains("text") || sourceId == "text_gdiplus" || sourceId == "text_ft2_source") {
        iconPath = ":/res/images/sources/text.svg";
    } else if (sourceId.contains("browser") || sourceId == "browser_source") {
        iconPath = ":/res/images/sources/globe.svg";
    } else if (sourceId.contains("capture") || sourceId.contains("window") || sourceId == "window_capture" || sourceId == "game_capture" || sourceId == "monitor_capture") {
        iconPath = ":/res/images/sources/window.svg";
    } else if (sourceId.contains("audio") || sourceId.contains("wasapi") || sourceId == "wasapi_input_capture" || sourceId == "wasapi_output_capture") {
        iconPath = ":/res/images/sources/audio-output.svg";
    } else if (sourceId.contains("video") || sourceId.contains("camera") || sourceId.contains("dshow") || sourceId == "dshow_input" || sourceId == "v4l2_input") {
        iconPath = ":/res/images/sources/camera.svg";
    } else if (sourceId.contains("media") || sourceId == "ffmpeg_source" || sourceId == "vlc_source") {
        iconPath = ":/res/images/sources/media.svg";
    } else if (sourceId.contains("scene") || sourceId == "scene") {
        iconPath = ":/res/images/sources/scene.svg";
    } else if (sourceId.contains("group")) {
        iconPath = ":/res/images/sources/group.svg";
    } else {
        iconPath = ":/res/images/sources/default.svg";
    }
    
    QIcon icon(iconPath);
    return icon;
}

// Tint an icon with a color
QIcon SceneCleanerWindow::TintIcon(const QIcon &icon, const QColor &color)
{
    if (icon.isNull())
        return icon;
    
    QPixmap pixmap = icon.pixmap(16, 16);
    if (pixmap.isNull())
        return icon;
    
    QPainter painter(&pixmap);
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(pixmap.rect(), color);
    painter.end();
    
    return QIcon(pixmap);
}

// Get effective scene count for a source (considering pending changes)
int SceneCleanerWindow::GetEffectiveSceneCount(const std::string &sourceName)
{
    // Start with original scenes
    std::set<std::string> effectiveScenes;
    auto it = originalState.find(sourceName);
    if (it != originalState.end()) {
        effectiveScenes = it->second;
    }
    
    // Apply pending changes
    for (const auto &change : pendingChanges) {
        if (change.sourceName == sourceName) {
            if (change.addToScene) {
                effectiveScenes.insert(change.sceneName);
            } else {
                effectiveScenes.erase(change.sceneName);
            }
        }
    }
    
    return static_cast<int>(effectiveScenes.size());
}

// Get all sources that would have 0 scenes after pending changes
std::set<std::string> SceneCleanerWindow::GetOrphanedSources()
{
    std::set<std::string> orphaned;
    
    for (const auto &pair : sourceToScenes) {
        if (pendingDeletions.find(pair.first) != pendingDeletions.end())
            continue;  // Already marked for deletion
            
        if (GetEffectiveSceneCount(pair.first) == 0) {
            orphaned.insert(pair.first);
        }
    }
    
    return orphaned;
}

// Update a single source list item's appearance
void SceneCleanerWindow::UpdateSourceListItem(const std::string &sourceName)
{
    for (int i = 0; i < sourceList->count(); i++) {
        QListWidgetItem *item = sourceList->item(i);
        if (item->data(Qt::UserRole).toString().toStdString() == sourceName) {
            int sceneCount = GetEffectiveSceneCount(sourceName);
            bool isOrphaned = (sceneCount == 0);
            
            // Update text
            QString displayText = QString::fromStdString(sourceName) +
                                  QString(" (%1 scenes)").arg(sceneCount);
            item->setText(displayText);
            
            // Update text color
            if (isOrphaned) {
                item->setForeground(QBrush(QColor(255, 50, 50)));  // Red for orphaned
            } else {
                item->setData(Qt::ForegroundRole, QVariant());  // Reset to default
            }
            
            // Update icon with matching color
            obs_source_t *source = obs_get_source_by_name(sourceName.c_str());
            if (source) {
                QIcon baseIcon = GetSourceIcon(source);
                if (!baseIcon.isNull()) {
                    if (isOrphaned) {
                        item->setIcon(TintIcon(baseIcon, QColor(255, 0, 0)));
                    } else {
                        item->setIcon(baseIcon);
                    }
                }
                obs_source_release(source);
            }
            
            break;
        }
    }
}

// Update all source items
void SceneCleanerWindow::UpdateAllSourceItems()
{
    for (const auto &pair : sourceToScenes) {
        UpdateSourceListItem(pair.first);
    }
}

// Callback for enumerating scene items - just collect names
static bool EnumSceneItemCallback(obs_scene_t *scene, obs_sceneitem_t *item, void *param)
{
    auto *sources = static_cast<std::vector<std::string> *>(param);
    obs_source_t *source = obs_sceneitem_get_source(item);
    if (source) {
        const char *name = obs_source_get_name(source);
        if (name) {
            sources->push_back(name);
        }
    }
    return true; // continue enumeration
}

void SceneCleanerWindow::RefreshData()
{
    sourceToScenes.clear();
    originalState.clear();
    pendingChanges.clear();
    pendingDeletions.clear();
    sourceList->clear();
    ClearSceneList();
    deleteButton->setEnabled(false);

    // Get all scenes
    struct obs_frontend_source_list scenes = {};
    obs_frontend_get_scenes(&scenes);

    for (size_t i = 0; i < scenes.sources.num; i++) {
        obs_source_t *sceneSource = scenes.sources.array[i];
        const char *sceneName = obs_source_get_name(sceneSource);
        obs_scene_t *scene = obs_scene_from_source(sceneSource);

        if (!scene || !sceneName)
            continue;

        std::vector<std::string> sourcesInScene;
        obs_scene_enum_items(scene, EnumSceneItemCallback, &sourcesInScene);

        for (const auto &srcName : sourcesInScene) {
            sourceToScenes[srcName].push_back(sceneName);
            originalState[srcName].insert(sceneName);
        }
    }

    obs_frontend_source_list_free(&scenes);

    // Populate source list with icons
    for (const auto &pair : sourceToScenes) {
        QString displayText = QString::fromStdString(pair.first) +
                              QString(" (%1 scenes)").arg(pair.second.size());
        QListWidgetItem *item = new QListWidgetItem(displayText);
        item->setData(Qt::UserRole, QString::fromStdString(pair.first));
        
        // Look up source to get icon
        obs_source_t *source = obs_get_source_by_name(pair.first.c_str());
        if (source) {
            QIcon icon = GetSourceIcon(source);
            if (!icon.isNull()) {
                item->setIcon(icon);
            }
            obs_source_release(source);
        }
        
        sourceList->addItem(item);
    }

    statusLabel->setText(QString("Found %1 sources across all scenes.").arg(sourceToScenes.size()));
}

void SceneCleanerWindow::PopulateSources()
{
    for (const auto &pair : sourceToScenes) {
        QString displayText = QString::fromStdString(pair.first) +
                              QString(" (%1 scenes)").arg(pair.second.size());
        QListWidgetItem *item = new QListWidgetItem(displayText);
        item->setData(Qt::UserRole, QString::fromStdString(pair.first));
        sourceList->addItem(item);
    }
}

void SceneCleanerWindow::OnSourceSelected()
{
    ClearSceneList();

    QListWidgetItem *currentItem = sourceList->currentItem();
    if (!currentItem) {
        deleteButton->setEnabled(false);
        return;
    }

    QString sourceName = currentItem->data(Qt::UserRole).toString();
    deleteButton->setEnabled(true);

    PopulateScenesForSource(sourceName.toStdString());
}

void SceneCleanerWindow::PopulateScenesForSource(const std::string &sourceName)
{
    // Get current state considering pending changes
    std::set<std::string> currentScenes;
    auto origIt = originalState.find(sourceName);
    if (origIt != originalState.end()) {
        currentScenes = origIt->second;
    }
    
    // Apply pending changes to determine current checkbox state
    for (const auto &change : pendingChanges) {
        if (change.sourceName == sourceName) {
            if (change.addToScene) {
                currentScenes.insert(change.sceneName);
            } else {
                currentScenes.erase(change.sceneName);
            }
        }
    }

    // Get all scenes to show which ones contain the source
    struct obs_frontend_source_list allScenes = {};
    obs_frontend_get_scenes(&allScenes);

    for (size_t i = 0; i < allScenes.sources.num; i++) {
        obs_source_t *sceneSource = allScenes.sources.array[i];
        const char *sceneName = obs_source_get_name(sceneSource);
        if (!sceneName)
            continue;

        bool isPresent = currentScenes.find(sceneName) != currentScenes.end();

        QListWidgetItem *item = new QListWidgetItem();
        item->setData(Qt::UserRole, QString::fromStdString(sceneName));
        item->setData(Qt::UserRole + 1, QString::fromStdString(sourceName));

        QCheckBox *checkbox = new QCheckBox(QString::fromStdString(sceneName));
        checkbox->setChecked(isPresent);
        checkbox->setProperty("sceneName", QString::fromStdString(sceneName));
        checkbox->setProperty("sourceName", QString::fromStdString(sourceName));

        connect(checkbox, &QCheckBox::stateChanged, this, &SceneCleanerWindow::OnSceneCheckChanged);

        sceneList->addItem(item);
        sceneList->setItemWidget(item, checkbox);
    }

    obs_frontend_source_list_free(&allScenes);
}

void SceneCleanerWindow::ClearSceneList()
{
    sceneList->clear();
}

void SceneCleanerWindow::OnSceneCheckChanged(int state)
{
    QCheckBox *checkbox = qobject_cast<QCheckBox *>(sender());
    if (!checkbox)
        return;

    QString sceneName = checkbox->property("sceneName").toString();
    QString sourceName = checkbox->property("sourceName").toString();

    // Check original state
    bool wasOriginallyPresent = false;
    auto origIt = originalState.find(sourceName.toStdString());
    if (origIt != originalState.end()) {
        wasOriginallyPresent = origIt->second.find(sceneName.toStdString()) != origIt->second.end();
    }
    
    bool wantPresent = (state == Qt::Checked);
    
    // Remove any existing pending change for this source+scene combination
    pendingChanges.erase(
        std::remove_if(pendingChanges.begin(), pendingChanges.end(),
            [&](const PendingChange &c) {
                return c.sourceName == sourceName.toStdString() && 
                       c.sceneName == sceneName.toStdString();
            }),
        pendingChanges.end()
    );
    
    // Only add pending change if different from original state
    if (wantPresent != wasOriginallyPresent) {
        PendingChange change;
        change.sourceName = sourceName.toStdString();
        change.sceneName = sceneName.toStdString();
        change.addToScene = wantPresent;
        pendingChanges.push_back(change);
    }
    
    // Update the source item appearance (count and color)
    UpdateSourceListItem(sourceName.toStdString());
    
    // Update status to show pending changes
    std::set<std::string> orphaned = GetOrphanedSources();
    if (pendingChanges.empty() && pendingDeletions.empty()) {
        statusLabel->setText(QString("Found %1 sources across all scenes.").arg(sourceToScenes.size()));
    } else {
        int totalChanges = pendingChanges.size() + pendingDeletions.size();
        if (!orphaned.empty()) {
            statusLabel->setText(QString("Pending changes: %1 (%2 sources will be orphaned)")
                .arg(totalChanges).arg(orphaned.size()));
        } else {
            statusLabel->setText(QString("Pending changes: %1").arg(totalChanges));
        }
    }
}

void SceneCleanerWindow::DeleteSelectedSource()
{
    QListWidgetItem *currentItem = sourceList->currentItem();
    if (!currentItem)
        return;

    QString sourceName = currentItem->data(Qt::UserRole).toString();

    QMessageBox::StandardButton reply = QMessageBox::question(
        this, "Confirm Delete",
        QString("Are you sure you want to remove '%1' from ALL scenes?\n\nThis will be applied when you click Save.").arg(sourceName),
        QMessageBox::Yes | QMessageBox::No);

    if (reply != QMessageBox::Yes)
        return;

    // Mark for deletion (will be applied on Save)
    pendingDeletions.insert(sourceName.toStdString());
    
    // Remove from visible list
    delete currentItem;
    ClearSceneList();
    deleteButton->setEnabled(false);
    
    // Update status
    int totalChanges = pendingChanges.size() + pendingDeletions.size();
    statusLabel->setText(QString("Pending changes: %1 (including deletion of '%2')").arg(totalChanges).arg(sourceName));
}

void SceneCleanerWindow::ApplyPendingChanges()
{
    // Apply pending additions/removals
    for (const auto &change : pendingChanges) {
        obs_source_t *sceneSource = obs_get_source_by_name(change.sceneName.c_str());
        if (!sceneSource)
            continue;

        obs_scene_t *scene = obs_scene_from_source(sceneSource);
        if (!scene) {
            obs_source_release(sceneSource);
            continue;
        }

        if (change.addToScene) {
            // Add source to scene
            obs_source_t *source = obs_get_source_by_name(change.sourceName.c_str());
            if (source) {
                obs_scene_add(scene, source);
                obs_source_release(source);
            }
        } else {
            // Remove source from scene
            obs_sceneitem_t *item = obs_scene_find_source(scene, change.sourceName.c_str());
            if (item) {
                obs_sceneitem_remove(item);
            }
        }

        obs_source_release(sceneSource);
    }
    
    // Apply pending deletions (remove from all scenes)
    for (const auto &sourceName : pendingDeletions) {
        auto it = originalState.find(sourceName);
        if (it != originalState.end()) {
            for (const auto &sceneName : it->second) {
                obs_source_t *sceneSource = obs_get_source_by_name(sceneName.c_str());
                if (!sceneSource)
                    continue;

                obs_scene_t *scene = obs_scene_from_source(sceneSource);
                if (scene) {
                    obs_sceneitem_t *item = obs_scene_find_source(scene, sourceName.c_str());
                    if (item) {
                        obs_sceneitem_remove(item);
                    }
                }
                obs_source_release(sceneSource);
            }
        }
    }
    
    pendingChanges.clear();
    pendingDeletions.clear();
}

void SceneCleanerWindow::DiscardPendingChanges()
{
    pendingChanges.clear();
    pendingDeletions.clear();
}

void SceneCleanerWindow::OnSave()
{
    // Check for orphaned sources (sources with no scenes after changes)
    std::set<std::string> orphaned = GetOrphanedSources();
    
    if (!orphaned.empty()) {
        QString orphanList;
        for (const auto &name : orphaned) {
            if (!orphanList.isEmpty())
                orphanList += ", ";
            orphanList += QString::fromStdString(name);
        }
        
        QMessageBox::StandardButton reply = QMessageBox::warning(
            this, "Sources Will Be Deleted",
            QString("The following sources have no scenes selected and will be deleted permanently:\n\n%1\n\nDo you want to continue?").arg(orphanList),
            QMessageBox::Cancel | QMessageBox::Ok);
        
        if (reply != QMessageBox::Ok)
            return;  // Go back to Scene Cleaner UI
        
        // Add orphaned sources to pending deletions
        for (const auto &name : orphaned) {
            pendingDeletions.insert(name);
        }
    }
    
    ApplyPendingChanges();
    accept();  // Close dialog
}

void SceneCleanerWindow::OnCancel()
{
    DiscardPendingChanges();
    reject();  // Close dialog without applying
}
