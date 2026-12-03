/**
 * projectM-qt -- Qt4 based projectM GUI
 * Copyright (C)2003-2004 projectM Team
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 * See 'LICENSE.txt' included within this release
 *
 */

#include "configfile.hpp"
#include "nullable.hpp"
#include "qplaylistfiledialog.hpp"
#include "qplaylistmodel.hpp"
#include "qpreseteditordialog.hpp"
#include "qpresetfiledialog.hpp"
#include "qpresettextedit.hpp"
#include "qprojectm_mainwindow.hpp"
#include "qprojectmconfigdialog.hpp"
#include "qeditorsettingsdialog.hpp"
#include "qprojectmwidget.hpp"
#include "qxmlplaylisthandler.hpp"
#include "ui_qpreseteditordialog.h"
#include "ui_qprojectm_mainwindow.h"

#include <QtWidgets>
#include <QRandomGenerator>
#include <QTextStream>
#include <QCloseEvent>
#include <QFileDialog>
#include <projectM-4/playlist.h>


class PlaylistWriteFunctor {
	public:
		PlaylistWriteFunctor(const QVector<QProjectM_MainWindow::PlaylistItemMetaData*>::iterator & begin,
			const QVector<QProjectM_MainWindow::PlaylistItemMetaData*>::iterator & end, const QString & desc) :
		 m_pos(begin), m_end(end), m_desc(desc) {}

		inline const QString & playlistDesc() const {
			return m_desc;
		}

		inline bool nextItem(QString & name, QString & url, int & rating, int & breedability) {

			if (m_pos == m_end)
				return false;

			const QProjectM_MainWindow::PlaylistItemMetaData & data = **m_pos;

			url = data.url;
			rating = data.rating;
			name = data.name;

			breedability = data.breedability;
			m_pos++;
			return true;
		}
	private:
		QVector<QProjectM_MainWindow::PlaylistItemMetaData*>::const_iterator m_pos;
		QVector<QProjectM_MainWindow::PlaylistItemMetaData*>::const_iterator m_end;

		const QString & m_desc;

};

QProjectM_MainWindow::QProjectM_MainWindow ( const QString& config_file, QMutex * audioMutex)
		:playlistItemCounter(0), m_QPresetEditorDialog(0), hHeader(0), vHeader(0), playlistModel(0),
		ui(0), configDialog(0), activePresetIndex(new Nullable<long>), _menuVisible(true),
		_menuAndStatusBarsVisible(true), m_QPresetFileDialog ( new QPresetFileDialog ( this ) ),
m_QPlaylistFileDialog( new QPlaylistFileDialog ( this ))
{
	Q_INIT_RESOURCE(application);

	ui = new Ui::QProjectM_MainWindow();
	ui->setupUi ( this );

	// Initialize historyHash early to prevent race conditions
	historyHash.insert(QString(), new PlaylistItemVector);

	m_QProjectMWidget = new QProjectMWidget ( config_file, this, audioMutex);

	m_timer = new QTimer ( this );
	connect ( m_timer, SIGNAL ( timeout() ), m_QProjectMWidget, SLOT ( update() ) );

	connect ( ui->lockPresetCheckBox, SIGNAL ( stateChanged ( int ) ),
	          m_QProjectMWidget, SLOT ( setPresetLock ( int ) ) );

	connect ( ui->shuffleEnabledCheckBox, SIGNAL ( stateChanged ( int ) ),
		  this, SLOT ( setShuffleEnabled ( int ) ) );

	connect ( ui->clearPresetList_PushButton, SIGNAL ( pressed() ),
	          this, SLOT ( clearPlaylist() ) );

	connect(ui->tableView, SIGNAL(resized(QResizeEvent *)), this, SLOT(refreshHeaders(QResizeEvent*)));

	connect(ui->tableView, SIGNAL(mousePressed(QMouseEvent*, const QModelIndexList &)), this,
		SLOT(popupPlaylistContextMenu(QMouseEvent*, const QModelIndexList &)));

	connect ( m_QProjectMWidget, SIGNAL ( projectM_Initialized(QProjectM*) ),
		  this, SLOT ( postProjectM_Initialize() ) );

    m_QProjectMWidget->makeCurrent();
	m_QProjectMWidget->setFocus();
	setCentralWidget ( m_QProjectMWidget );
	m_QProjectMWidget->installEventFilter(this);

	m_timer->start ( 0 );

	createActions();
	createMenus();
	createToolBars();
	createStatusBar();
	readSettings();

	readPlaylistSettings();

	ui->playerDockWidget->installEventFilter(this);
	updatePlayerLabelWidth();

	connect ( ui->tableView, SIGNAL ( activated ( const QModelIndex & ) ),
		  this, SLOT ( selectPlaylistItem ( const QModelIndex & ) ) );
	connect ( ui->tableView, SIGNAL ( clicked ( const QModelIndex & ) ),
		  this, SLOT ( changePresetAttribute ( const QModelIndex & ) ) );

	connect ( ui->presetSearchBarLineEdit, SIGNAL ( textChanged ( const QString& ) ),
		  this, SLOT ( updateFilteredPlaylist ( const QString& ) ) );
}

void QProjectM_MainWindow::dockLocationChanged(Qt::DockWidgetArea area) {
	dockWidgetArea = area;
}

#include <QMouseEvent>
void QProjectM_MainWindow::popupPlaylistContextMenu(QMouseEvent * mouseEvent,const QModelIndexList & items) {


		selectedPlaylistIndexes = items;

		if (items.empty()) {
			mouseEvent->accept();
			return;
		}

		if (mouseEvent->button() == Qt::RightButton) {

			QPoint point = mouseEvent->globalPosition().toPoint();
			playlistContextMenu->popup(point, ui->actionEdit_this_preset);
			mouseEvent->accept();
		} else {
			mouseEvent->accept();
		}
}

void QProjectM_MainWindow::readConfig(const QString& configFile ) {

	QSettings settings ( "projectM", "qprojectM" );

	if ( settings.value("FullscreenOnStartup", false).toBool() )
		this->setWindowState ( this->windowState() | Qt::WindowFullScreen );
	else
		this->setWindowState ( this->windowState() & ~Qt::WindowFullScreen );

	setMenuVisible(settings.value("MenuOnStartup", false).toBool());

    size_t windowWidth;
    size_t windowHeight;
	projectm_get_window_size(qprojectM()->instance(), &windowWidth, &windowHeight);

	// projectM 4.x: Shuffle is now in playlist library
	if (playlistModel && playlistModel->playlistHandle()) {
		bool shuffleEnabled = projectm_playlist_get_shuffle(playlistModel->playlistHandle());
		if (ui->shuffleEnabledCheckBox) {
			ui->shuffleEnabledCheckBox->setCheckState(shuffleEnabled ? Qt::Checked : Qt::Unchecked);
		}
		if (ui->shufflePushButton) {
			ui->shufflePushButton->setChecked(shuffleEnabled);
		}
	}

	bool isLocked = projectm_get_preset_locked(qprojectM()->instance());
	if (ui->pausePushButton) {
		ui->pausePushButton->setChecked(isLocked);
	}
	if (ui->lockPresetCheckBox) {
		ui->lockPresetCheckBox->setCheckState(isLocked ? Qt::Checked : Qt::Unchecked);
	}

	const qreal dpr = devicePixelRatio();
	int logicalW = (dpr > 0.0) ? std::max(1, qRound(static_cast<qreal>(windowWidth) / dpr)) : static_cast<int>(windowWidth);
	int logicalH = (dpr > 0.0) ? std::max(1, qRound(static_cast<qreal>(windowHeight) / dpr)) : static_cast<int>(windowHeight);
	this->resize(logicalW, logicalH);
}

QProjectM_MainWindow::~QProjectM_MainWindow()
{
	m_isClosing = true;
	writeSettings();

	for ( QHash<QString, PlaylistItemVector*>::iterator pos = historyHash.begin(); pos != historyHash.end(); ++pos )
	{
		if ( pos.value() )
			delete ( pos.value() );
	}

	if (ui)
		delete ( ui );

	if (activePresetIndex)
		delete (activePresetIndex);

}

void QProjectM_MainWindow::clearPlaylist()
{

	playlistModel->clear();
	updatePlaylistUrl(QString());

	for ( QHash<QString, PlaylistItemVector*>::iterator pos = historyHash.begin(); pos != historyHash.end(); ++pos )
	{
		delete ( pos.value() );
	}
	historyHash.clear();
	historyHash.insert ( QString(), new PlaylistItemVector );
	playlistItemMetaDataHash.clear();
	previousFilter = QString();
	activePresetIndex->nullify();

	ui->presetSearchBarLineEdit->clear();
}

QProjectM * QProjectM_MainWindow::qprojectM()
{

	return m_QProjectMWidget->qprojectM();
}


projectm* QProjectM_MainWindow::GetProjectM()
{
	return m_QProjectMWidget->qprojectM()->instance();
}

void QProjectM_MainWindow::addPCM(float * buffer, unsigned int bufferSize)
{
    // Queue audio for processing in render thread (thread-safe)
    if (m_QProjectMWidget) {
        m_QProjectMWidget->queueAudio(buffer, bufferSize);
    }
}

void QProjectM_MainWindow::updatePlaylistSelection ( bool hardCut )
{
	// projectM 4.x: Get current position from playlist API (no index parameter in signal)
	uint32_t index = 0;
	QString presetName;

	if (playlistModel && playlistModel->playlistHandle()) {
		index = projectm_playlist_get_position(playlistModel->playlistHandle());
		char* filename = projectm_playlist_item(playlistModel->playlistHandle(), index);
		if (filename) {
			presetName = QFileInfo(QString(filename)).fileName();
			projectm_playlist_free_string(filename);
		}
	}

	m_QProjectMWidget->showPresetOverlay(presetName);

	if ( hardCut )
	    statusBar()->showMessage ( QString( "*** Hard cut to \"%1\" ***" ).arg(presetName), 5000 );
	else
	    statusBar()->showMessage ( QString( "*** Soft cut to \"%1\" ***" ).arg(presetName), 5000);

	if (ui->currentPresetLabel) {
		QString displayName = presetName;
		if (displayName.endsWith(".milk", Qt::CaseInsensitive)) {
			displayName.chop(5);
		}
		ui->currentPresetLabel->setText(displayName.isEmpty() ? tr("No preset loaded") : displayName);
	}

	if (historyHash.contains(previousFilter) && historyHash[previousFilter] &&
	    index < static_cast<uint32_t>(historyHash[previousFilter]->size())) {
		*activePresetIndex = (*historyHash[previousFilter])[index];
	}

	if (playlistModel) {
		playlistModel->clearLoadingRow();
		playlistModel->updateItemHighlights();
	}
}

void QProjectM_MainWindow::selectPlaylistItem ( const QModelIndex & index )
{
	if ( index.column() > 0 )
		return;

	selectPlaylistItem(index.row());

}

void QProjectM_MainWindow::selectPlaylistItem ( int rowIndex)
{
	// projectM 4.x: Use playlist API for preset selection
	// Defer to paintGL where the GL context is current (preset loading compiles shaders)
	if (playlistModel && playlistModel->playlistHandle()) {
		auto* playlist = playlistModel->playlistHandle();
		char* fn = projectm_playlist_item(playlist, static_cast<uint32_t>(rowIndex));
		QString path;
		if (fn) {
			path = QString::fromUtf8(fn);
			QString name = QFileInfo(path).fileName();
			if (name.endsWith(".milk", Qt::CaseInsensitive)) name.chop(5);
			if (ui->currentPresetLabel) ui->currentPresetLabel->setText(name);
			projectm_playlist_free_string(fn);
		}

		if (ui->editorDockWidget && ui->editorDockWidget->isVisible() && !path.isEmpty()) {
			if (!openPresetInEditor(path, rowIndex)) {
				return;
			}
			m_QProjectMWidget->setPresetLock(1);
		}

		playlistModel->setLoadingRow(rowIndex);
		auto* model = playlistModel;
		qprojectMWidget()->queueGLOperation([model, playlist, rowIndex]() {
			projectm_playlist_set_position(playlist, static_cast<uint32_t>(rowIndex), false);
			QMetaObject::invokeMethod(model, "clearLoadingRow", Qt::QueuedConnection);
		});
	}
	*activePresetIndex = rowIndex;

	playlistModel->updateItemHighlights();

}

void QProjectM_MainWindow::postProjectM_Initialize()

{
	QSettings qSettings("projectM", "qprojectM");

	playlistModel = new QPlaylistModel ( qprojectM()->instance(), this );
	ui->tableView->setModel ( playlistModel );

	/// @bug only do this at startup? fix me
	//static bool firstOfRefreshPlaylist = true;

	QString url;

	//if (firstOfRefreshPlaylist) {
	//if (firstOfRefreshPlaylist) {
		QString playlistFile;
		if ((playlistFile = qSettings.value("PlaylistFile", QString()).toString()) == QString())
        {
			// projectM 4.x: Settings API removed, just use empty URL
			url = QString();
        }
		else
			url = playlistFile;

		if (!playlistModel->readPlaylist(url))
			url = QString();

		updatePlaylistUrl(url);

		refreshPlaylist();

		if (playlistModel && playlistModel->playlistHandle()) {
			auto* playlist = playlistModel->playlistHandle();
			if (projectm_playlist_size(playlist) > 0) {
				char* fn = projectm_playlist_item(playlist, 0);
				if (fn) {
					QString name = QFileInfo(QString(fn)).fileName();
					if (name.endsWith(".milk", Qt::CaseInsensitive)) name.chop(5);
					if (ui->currentPresetLabel) ui->currentPresetLabel->setText(name);
					projectm_playlist_free_string(fn);
				}
				playlistModel->setLoadingRow(0);
				auto* model = playlistModel;
				m_QProjectMWidget->queueGLOperation([model, playlist]() {
					projectm_playlist_set_position(playlist, 0, true);
					QMetaObject::invokeMethod(model, "clearLoadingRow", Qt::QueuedConnection);
				});
			}
		}

	if (!configDialog) {
		configDialog = new QProjectMConfigDialog(m_QProjectMWidget->configFile(), m_QProjectMWidget, this);
	}

	readConfig(m_QProjectMWidget->configFile());

	// Load preset overlay toggle setting
	m_QProjectMWidget->setOverlayEnabled(
		qSettings.value("showPresetOverlay", true).toBool());

	// projectM 4.x: presetSwitchedSignal now only has bool parameter (no index)
	connect ( m_QProjectMWidget->qprojectM(), SIGNAL ( presetSwitchedSignal ( bool ) ),
		  this, SLOT ( updatePlaylistSelection ( bool ) ) );
	connect ( m_QProjectMWidget->qprojectM(), SIGNAL ( presetSwitchFailedSignal ( const QString &, const QString & ) ),
		  this, SLOT ( handleFailedPresetSwitch( const QString &, const QString &) ) );

	connect ( playlistModel, &QPlaylistModel::presetSwitched,
		  this, [this](bool is_hard_cut, unsigned int) {
			  updatePlaylistSelection(is_hard_cut);
		  });
	connect ( playlistModel, &QPlaylistModel::presetSwitchFailed,
		  this, [this](const QString & filename, const QString & message) {
			  handleFailedPresetSwitch(filename, message);
		  });

	// projectM 4.x: Rating signal removed

	connect ( m_QProjectMWidget->qprojectM(), SIGNAL ( presetSwitchedSignal ( bool ) ),
		  playlistModel, SLOT ( updateItemHighlights() ) );

	disconnect (m_QProjectMWidget);
	connect ( m_QProjectMWidget, SIGNAL ( presetLockChanged ( bool ) ),
		  playlistModel, SLOT ( updateItemHighlights() ) );
	connect ( m_QProjectMWidget, &QProjectMWidget::presetLockChanged, this, [this](bool isLocked) {
		if (ui->pausePushButton && ui->pausePushButton->isChecked() != isLocked) {
			QSignalBlocker blocker(ui->pausePushButton);
			ui->pausePushButton->setChecked(isLocked);
		}
		if (ui->lockPresetCheckBox && (ui->lockPresetCheckBox->checkState() == Qt::Checked) != isLocked) {
			QSignalBlocker blocker(ui->lockPresetCheckBox);
			ui->lockPresetCheckBox->setCheckState(isLocked ? Qt::Checked : Qt::Unchecked);
		}
	});

	disconnect(ui->presetSearchBarLineEdit);
	connect ( ui->presetSearchBarLineEdit, SIGNAL ( textChanged ( const QString& ) ),
		  playlistModel, SLOT ( updateItemHighlights() ) );

	disconnect(ui->tableView);


	connect(ui->tableView, SIGNAL(deletesRequested(const QModelIndexList&)),
		this, SLOT(removePlaylistItems(const QModelIndexList&)));

	connect(ui->tableView, SIGNAL(internalDragAndDropRequested(const QModelIndexList &, const QModelIndex &)),
		this, SLOT(dragAndDropPlaylistItems(const QModelIndexList &, const QModelIndex &)));
	connect(qprojectMWidget(), SIGNAL(projectM_BeforeDestroy()),
		this, SLOT(clearPlaylistModel()), Qt::DirectConnection);

	/// @bug hack: shouldn't have to change width for this to work correctly
	m_QProjectMWidget->resize(m_QProjectMWidget->size().width()-1, m_QProjectMWidget->size().height());

	// Ensure window is visible after OpenGL initialization
	this->show();
	this->raise();
	this->activateWindow();
}

void QProjectM_MainWindow::openPresetEditorDialog(int rowIndex) {


	qprojectMWidget()->seizePresetLock();

	if (!m_QPresetEditorDialog) {
		m_QPresetEditorDialog = new QPresetEditorDialog(qprojectMWidget());
		connect(m_QPresetEditorDialog, SIGNAL(presetModified(int)),
			this, SLOT(selectPlaylistItem(int)));
	}

	Q_ASSERT(historyHash.contains(previousFilter));
	Q_ASSERT(playlistItemMetaDataHash.contains((*historyHash[previousFilter])[rowIndex]));
	const QString presetUrl = playlistItemMetaDataHash[(*historyHash[previousFilter])[rowIndex]].url;

	m_QPresetEditorDialog->setPreset(presetUrl, rowIndex);

	if (m_QPresetEditorDialog->exec()) {

	}

	qprojectMWidget()->releasePresetLock();

}


void QProjectM_MainWindow::clearPlaylistModel() {
	/// put in a dummy model until projectM is reinitialized
	ui->tableView->setModel(new QStandardItemModel(this));
	if (playlistModel)
		delete(playlistModel);

	playlistModel = 0;
}

void QProjectM_MainWindow::dragAndDropPlaylistItems(const QModelIndexList & indices, const QModelIndex & targetIndex) {

	/// @bug only first index of the indices passed in is supported!
	QModelIndex firstIndex = indices.value(0);

	PlaylistItemMetaData metaData = playlistItemMetaDataHash[historyHash[previousFilter]->value(firstIndex.row())];

	int newIndex;
	if (targetIndex.row() < firstIndex.row()) {
		newIndex = targetIndex.row();
	}
	else if (targetIndex.row() > firstIndex.row())
	{
		newIndex = targetIndex.row()-1;
	}
	else
	{
		// Self drag event ignored
		// abort();
		return;
	}

	QModelIndexList singularList;
	singularList.append(firstIndex);

	removePlaylistItems(singularList);
	insertPlaylistItem(metaData, newIndex);
	ui->presetPlayListDockWidget->setWindowModified ( true );
}

void QProjectM_MainWindow::setMenuAndStatusBarsVisible(bool visible) {
	setMenuVisible(visible);
	setStatusBarVisible(visible);
	_menuAndStatusBarsVisible = visible;
}

void QProjectM_MainWindow::readPlaylistSettings() {
	const QSettings settings ( "projectM", "qprojectM" );

	if (settings.contains("windowState")) {
		return;
	}

	const QPoint playlistPos = settings.value("playlistPos",
		 QPoint(200,200)).toPoint();

	bool playlistDocked = settings.value("playlistDocked", true).toBool();

	const QSize playlistWindowSize = settings.value("playlistWindowSize", QSize(300,800)).toSize();

	int dockArea = settings.value("playlistDockLocation", static_cast<int>(Qt::LeftDockWidgetArea)).toInt();
	addDockWidget(static_cast<Qt::DockWidgetArea>(dockArea), ui->presetPlayListDockWidget);

	if (!playlistDocked) {
		ui->presetPlayListDockWidget->setFloating(true);
		ui->presetPlayListDockWidget->move(playlistPos);
		ui->presetPlayListDockWidget->resize(playlistWindowSize);
	}
}

void QProjectM_MainWindow::setMenuVisible(bool visible) {
	// Save current geometry before toggling
	QRect currentGeometry = geometry();

	if (visible) {
		menuBar()->show();
	} else {
		menuBar()->hide();
	}
	_menuVisible = visible;
	if (ui->actionToggleMenuBar && ui->actionToggleMenuBar->isChecked() != visible) {
		ui->actionToggleMenuBar->setChecked(visible);
	}

	// Restore geometry after a brief delay to let Qt finish layout
	QTimer::singleShot(10, this, [this, currentGeometry]() {
		setGeometry(currentGeometry);
	});
}

void QProjectM_MainWindow::setMenuBarVisible(bool visible) {
	setMenuVisible(visible);
}

void QProjectM_MainWindow::setStatusBarVisible(bool visible) {
	if (visible) {
		statusBar()->show();
	} else {
		statusBar()->hide();
	}
	if (ui->actionToggleStatusBar && ui->actionToggleStatusBar->isChecked() != visible) {
		ui->actionToggleStatusBar->setChecked(visible);
	}
}

void QProjectM_MainWindow::setPlaylistDockVisible(bool visible) {
	ui->presetPlayListDockWidget->setVisible(visible);
	if (ui->actionTogglePlaylistDock && ui->actionTogglePlaylistDock->isChecked() != visible) {
		ui->actionTogglePlaylistDock->setChecked(visible);
	}
	QSettings settings("projectM", "qprojectM");
	settings.setValue("showPlaylistDock", visible);
}

void QProjectM_MainWindow::setPlayerDockVisible(bool visible) {
	ui->playerDockWidget->setVisible(visible);
	if (ui->actionTogglePlayerDock && ui->actionTogglePlayerDock->isChecked() != visible) {
		ui->actionTogglePlayerDock->setChecked(visible);
	}
	QSettings settings("projectM", "qprojectM");
	settings.setValue("showPlayerDock", visible);
}

void QProjectM_MainWindow::setEditorDockVisible(bool visible) {
	if (!visible && !warnIfEditorModified()) {
		if (ui->actionToggleEditorDock) {
			ui->actionToggleEditorDock->setChecked(true);
		}
		return;
	}
	ui->editorDockWidget->setVisible(visible);
	if (ui->actionToggleEditorDock && ui->actionToggleEditorDock->isChecked() != visible) {
		ui->actionToggleEditorDock->setChecked(visible);
	}
	QSettings settings("projectM", "qprojectM");
	settings.setValue("showEditorDock", visible);
}

bool QProjectM_MainWindow::warnIfEditorModified() {
	if (!ui->editorTextEdit || !ui->editorTextEdit->document()->isModified()) {
		return true;
	}
	QMessageBox::StandardButton ret = QMessageBox::warning(
		this,
		tr("Unsaved Preset Changes"),
		tr("The preset in the editor has unsaved changes.\nDo you want to save them before proceeding?"),
		QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
		QMessageBox::Save
	);
	if (ret == QMessageBox::Save) {
		return saveEditorPreset();
	} else if (ret == QMessageBox::Discard) {
		ui->editorTextEdit->document()->setModified(false);
		ui->editorDockWidget->setWindowModified(false);
		return true;
	} else {
		return false;
	}
}

bool QProjectM_MainWindow::openPresetInEditor(const QString& url, int rowIndex) {
	if (!warnIfEditorModified()) {
		return false;
	}
	m_editorPresetUrl = url;
	m_editorPresetIndex = rowIndex;
	bool ok = ui->editorTextEdit->loadPresetText(url);
	QString filename = QFileInfo(url).fileName();
	ui->editorDockWidget->setWindowTitle(QString("Preset Editor - %1[*]").arg(filename));
	ui->editorDockWidget->setWindowModified(false);
	return ok;
}

void QProjectM_MainWindow::applyEditorPresetToViewer() {
	if (!ui->editorTextEdit)
		return;
	QString text = ui->editorTextEdit->toPlainText();
	QByteArray data = text.toUtf8();
	auto* pm = qprojectM()->instance();
	qprojectMWidget()->queueGLOperation([pm, data]() {
		projectm_load_preset_data(pm, data.constData(), false);
	});
	statusBar()->showMessage(tr("Loaded editor preset into viewer"), 3000);
}

bool QProjectM_MainWindow::saveEditorPreset() {
	if (m_editorPresetUrl.isEmpty()) {
		return saveAsEditorPreset();
	}
	bool ok = ui->editorTextEdit->savePresetText(m_editorPresetUrl);
	if (ok) {
		ui->editorDockWidget->setWindowModified(false);
		statusBar()->showMessage(tr("Saved %1").arg(m_editorPresetUrl), 3000);
	}
	return ok;
}

bool QProjectM_MainWindow::saveAsEditorPreset() {
	QString dir = m_editorPresetUrl.isEmpty() ? QString() : QFileInfo(m_editorPresetUrl).absolutePath();
	QString filter = tr("Milkdrop Presets (*.milk);;All Files (*)");
	QString filename = QFileDialog::getSaveFileName(this, tr("Save Preset As"), dir, filter);
	if (filename.isEmpty()) {
		return false;
	}
	if (!filename.endsWith(".milk", Qt::CaseInsensitive)) {
		filename += ".milk";
	}
	m_editorPresetUrl = filename;
	bool ok = ui->editorTextEdit->savePresetText(m_editorPresetUrl);
	if (ok) {
		QString baseName = QFileInfo(m_editorPresetUrl).fileName();
		ui->editorDockWidget->setWindowTitle(QString("Preset Editor - %1[*]").arg(baseName));
		ui->editorDockWidget->setWindowModified(false);
		statusBar()->showMessage(tr("Saved as %1").arg(m_editorPresetUrl), 3000);
	}
	return ok;
}

void QProjectM_MainWindow::revertEditorPreset() {
	if (!m_editorPresetUrl.isEmpty()) {
		ui->editorTextEdit->loadPresetText(m_editorPresetUrl);
		ui->editorDockWidget->setWindowModified(false);
	}
}

void QProjectM_MainWindow::openEditorSettingsDialog() {
	if (!m_editorSettingsDialog) {
		m_editorSettingsDialog = new QEditorSettingsDialog(this);
		connect(m_editorSettingsDialog, &QEditorSettingsDialog::settingsApplied,
		        this, [this](const QFont& font, bool lineWrap, int tabWidth) {
			        if (ui->editorTextEdit) {
				        ui->editorTextEdit->setEditorFont(font);
				        ui->editorTextEdit->setLineWrapMode(lineWrap ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
				        ui->editorTextEdit->setTabStopDistance(ui->editorTextEdit->fontMetrics().horizontalAdvance(' ') * tabWidth);
			        }
		        });
	}
	m_editorSettingsDialog->show();
	m_editorSettingsDialog->raise();
	m_editorSettingsDialog->activateWindow();
}

void QProjectM_MainWindow::playPreviousPreset() {
	if (playlistModel && playlistModel->playlistHandle()) {
		auto* playlist = playlistModel->playlistHandle();
		uint32_t size = projectm_playlist_size(playlist);
		if (size > 0) {
			uint32_t currentPos = projectm_playlist_get_position(playlist);
			uint32_t prevIndex = (currentPos + size - 1) % size;
			char* fn = projectm_playlist_item(playlist, prevIndex);
			if (fn) {
				QString name = QFileInfo(QString::fromUtf8(fn)).fileName();
				if (name.endsWith(".milk", Qt::CaseInsensitive)) name.chop(5);
				if (ui->currentPresetLabel) ui->currentPresetLabel->setText(name);
				projectm_playlist_free_string(fn);
			}
			playlistModel->setLoadingRow(static_cast<int>(prevIndex));
		}
		auto* model = playlistModel;
		qprojectMWidget()->queueGLOperation([model, playlist]() {
			projectm_playlist_play_previous(playlist, false);
			QMetaObject::invokeMethod(model, "clearLoadingRow", Qt::QueuedConnection);
		});
	}
}

void QProjectM_MainWindow::playNextPreset() {
	if (playlistModel && playlistModel->playlistHandle()) {
		auto* playlist = playlistModel->playlistHandle();
		uint32_t size = projectm_playlist_size(playlist);
		if (size > 0) {
			uint32_t nextIndex = (projectm_playlist_get_position(playlist) + 1) % size;
			char* fn = projectm_playlist_item(playlist, nextIndex);
			if (fn) {
				QString name = QFileInfo(QString::fromUtf8(fn)).fileName();
				if (name.endsWith(".milk", Qt::CaseInsensitive)) name.chop(5);
				if (ui->currentPresetLabel) ui->currentPresetLabel->setText(name);
				projectm_playlist_free_string(fn);
			}
			playlistModel->setLoadingRow(static_cast<int>(nextIndex));
		}
		auto* model = playlistModel;
		qprojectMWidget()->queueGLOperation([model, playlist]() {
			projectm_playlist_play_next(playlist, false);
			QMetaObject::invokeMethod(model, "clearLoadingRow", Qt::QueuedConnection);
		});
	}
}

void QProjectM_MainWindow::toggleShuffle() {
	if (ui->shufflePushButton) {
		setShuffleEnabled(ui->shufflePushButton->isChecked() ? Qt::Checked : Qt::Unchecked);
	}
}

void QProjectM_MainWindow::togglePause() {
	bool currentlyLocked = projectm_get_preset_locked(qprojectM()->instance());
	m_QProjectMWidget->setPresetLock(!currentlyLocked ? 1 : 0);
}

void QProjectM_MainWindow::changePresetAttribute ( const QModelIndex & index )
{
	// projectM 4.x: Rating system removed
	Q_UNUSED(index);
	return;
}

void QProjectM_MainWindow::keyReleaseEvent ( QKeyEvent * e )
{

	QModelIndex modelIndex;
	switch ( e->key() )
	{

		case Qt::Key_E:
			if (e->modifiers() & Qt::ControlModifier) {
				if (activePresetIndex->hasValue())
					openPresetEditorDialog(historyHash[previousFilter]->indexOf(activePresetIndex->value()));
			} else
				e->ignore();
			return;
		case Qt::Key_Space:
		case Qt::Key_ScrollLock:
		case Qt::Key_L:

			if (!(e->modifiers() & Qt::ControlModifier)) {
				if ( ui->presetSearchBarLineEdit->hasFocus() )
					return;

				if (ui->tableView->hasFocus())
					return;
			}

			togglePause();
			return;
		case Qt::Key_Y:
			if (!(e->modifiers() & Qt::ControlModifier)) {
				if ( ui->presetSearchBarLineEdit->hasFocus() )
					return;

				if (ui->tableView->hasFocus())
					return;
			}

			if ( ui->shufflePushButton )
			{
				setShuffleEnabled(ui->shufflePushButton->isChecked() ? Qt::Unchecked : Qt::Checked);
			}
			else if ( ui->shuffleEnabledCheckBox )
			{
				setShuffleEnabled(ui->shuffleEnabledCheckBox->checkState() == Qt::Checked ? Qt::Unchecked : Qt::Checked);
			}

			return;

		case Qt::Key_F1:
			return;
			//emit(keyPressed m_QProjectMWidget,
		case Qt::Key_F:
		{
			if (!(e->modifiers() & Qt::ControlModifier)) {
				if ( ui->presetSearchBarLineEdit->hasFocus() )
					return;

				if (ui->tableView->hasFocus())
					return;
			}

			bool projectM_HadFocus = qprojectMWidget()->hasFocus();
			this->setWindowState ( this->windowState() ^ Qt::WindowFullScreen );

			if (projectM_HadFocus || !_menuVisible)
				qprojectMWidget()->setFocus();

			return;
		}

             case Qt::Key_B:
                        if (!(e->modifiers() & Qt::ControlModifier)) {
                                if ( ui->presetSearchBarLineEdit->hasFocus() )
                                        return;

                                if (ui->tableView->hasFocus())
                                        return;
                        }

                        setMenuAndStatusBarsVisible(!_menuAndStatusBarsVisible);
			return;

		case Qt::Key_M:
			if (!(e->modifiers() & Qt::ControlModifier)) {
				if ( ui->presetSearchBarLineEdit->hasFocus() )
					return;

				if (ui->tableView->hasFocus())
					return;
			}

			setMenuVisible(!_menuVisible);

			refreshHeaders();

			return;

		case Qt::Key_R:
			// Random preset selection - deferred to paintGL where GL context is current
			if (!(e->modifiers() & Qt::ControlModifier)) {
				if ( ui->presetSearchBarLineEdit->hasFocus() )
					return;

				if (ui->tableView->hasFocus())
					return;
			}
			if (playlistModel && playlistModel->playlistHandle()) {
				auto* playlist = playlistModel->playlistHandle();
				uint32_t size = projectm_playlist_size(playlist);
				if (size > 0) {
					uint32_t randomIndex = QRandomGenerator::global()->bounded(size);
					playlistModel->setLoadingRow(static_cast<int>(randomIndex));
					auto* model = playlistModel;
					qprojectMWidget()->queueGLOperation([model, playlist, randomIndex]() {
						projectm_playlist_set_position(playlist, randomIndex, false);
						QMetaObject::invokeMethod(model, "clearLoadingRow", Qt::QueuedConnection);
					});
				}
			}
			return;

		case Qt::Key_N:
			if (!(e->modifiers() & Qt::ControlModifier)) {
				if ( ui->presetSearchBarLineEdit->hasFocus() )
					return;
				if (ui->tableView->hasFocus())
					return;
			}
			playNextPreset();
			return;

		case Qt::Key_P:
			if (!(e->modifiers() & Qt::ControlModifier)) {
				if ( ui->presetSearchBarLineEdit->hasFocus() )
					return;
				if (ui->tableView->hasFocus())
					return;
			}
			playPreviousPreset();
			return;

		case Qt::Key_H:
			// Toggle playlist visibility independently
			if (!(e->modifiers() & Qt::ControlModifier)) {
				if ( ui->presetSearchBarLineEdit->hasFocus() )
					return;
				if (ui->tableView->hasFocus())
					return;
			}
			if (ui->presetPlayListDockWidget->isVisible()) {
				ui->presetPlayListDockWidget->hide();
			} else {
				ui->presetPlayListDockWidget->show();
			}
			return;

		case Qt::Key_I:
			// Toggle preset name overlay
			if (!(e->modifiers() & Qt::ControlModifier)) {
				if ( ui->presetSearchBarLineEdit->hasFocus() )
					return;
				if (ui->tableView->hasFocus())
					return;
			}
			{
				bool newState = !m_QProjectMWidget->overlayEnabled();
				m_QProjectMWidget->setOverlayEnabled(newState);
				statusBar()->showMessage(
					newState ? tr("Preset overlay: ON") : tr("Preset overlay: OFF"), 3000);
			}
			return;

		default:
			break;
	}

}


void QProjectM_MainWindow::refreshHeaders(QResizeEvent * event) {
	Q_UNUSED(event);

	if (!hHeader && ui && ui->tableView) {
		hHeader = ui->tableView->horizontalHeader();
	}

	if (!hHeader || hHeader->count() <= 0 || !ui || !ui->tableView) {
		return;
	}

	hHeader->setSectionResizeMode ( 0, QHeaderView::Fixed);
	int width = std::max(50, ui->tableView->size().width() - 20);
	hHeader->resizeSection(0, width);
}


bool QProjectM_MainWindow::warnIfPlaylistModified() {

	if (ui->presetPlayListDockWidget->isWindowModified()) {
		int ret = QMessageBox::warning(this, tr("Warning: unsaved playlist!"),
					       tr("The open playlist has been modified.\n"
							       "Do you want to save your changes?"),
	      QMessageBox::Save | QMessageBox::Discard
			      | QMessageBox::Cancel,
	 QMessageBox::Save);

		switch (ret) {
			case QMessageBox::Save:
				savePlaylistButtonClick();
				return true;
			case QMessageBox::Discard:
				ui->presetPlayListDockWidget->setWindowModified(false);
				return true;
			case QMessageBox::Cancel:
				return false;
			default:
				return true;
		}
	}
	return true;
}

void QProjectM_MainWindow::closeEvent ( QCloseEvent *event )
{
	if (!warnIfPlaylistModified()) {
		event->ignore();
		return;
	}

	if (!warnIfEditorModified()) {
		event->ignore();
		return;
	}

	m_isClosing = true;
	writeSettings();

	if (m_timer) {
		m_timer->stop();
	}
	event->accept();
	qApp->quit();
}

void QProjectM_MainWindow::insertPresetsDialog() {

	if (selectedPlaylistIndexes.empty())
		return;

	return addPresetsDialog(selectedPlaylistIndexes[0]);

}

void QProjectM_MainWindow::addPresetsDialog() {
	return addPresetsDialog(QModelIndex());
}

void QProjectM_MainWindow::addPresetsDialog(const QModelIndex & index)
{

	/// @bug this probably isn't thread safe
	if ( m_QPresetFileDialog->exec() )
	{
		const QStringList & files = m_QPresetFileDialog->selectedFiles();

		int i = 0;
		for ( QStringList::const_iterator pos = files.begin();
		        pos != files.end(); ++pos )
		{
			if ( *pos != "" ) {

				Nullable<int> row;
				if (index != QModelIndex() && index.isValid()) {

					if (index.row() == 0)
						row = 0;
					else
						row = index.row()-1;
				}
				loadFile ( *pos, 3, 3, row);
				i++;
			}
		}


		PlaylistItemVector * playlistItems = historyHash.value ( QString() );

		for ( QHash<QString, PlaylistItemVector*>::iterator pos = historyHash.begin(); pos != historyHash.end(); ++pos )
		{
			if ( pos.key() != QString() )
				delete ( pos.value() );
		}

		historyHash.clear();
		historyHash.insert ( QString(), playlistItems );

		updateFilteredPlaylist ( previousFilter );
		ui->presetPlayListDockWidget->setWindowModified ( true );
	}

	//playlistModel->setHeaderData(0, Qt::Horizontal, tr("Preset"));//, Qt::DisplayRole);
}

void QProjectM_MainWindow::savePlaylist()
{

	//m_currentPlaylistUrl = file;

	if ( m_currentPlaylistUrl == QString() )
	{
		qDebug() << "current playlist file null!" ;
		return;
	}

	/// @idea add ability to save filtered list
	#if 0
		if ( playlistModel->writePlaylist ( m_currentPlaylistUrl ) ) {
		this->ui->statusbar->showMessage ( QString ( "Saved cropped preset playlist \"%1\" successfully." ).arg ( m_currentPlaylistUrl ), 3000 );
		this->ui->presetPlayListDockWidget->setWindowModified ( false );
		}
	#endif

	QFile qfile(m_currentPlaylistUrl);

 	if (!qfile.open(QIODevice::WriteOnly)) {
		QMessageBox::warning (0, "Playlist Save Error", QString("There was a problem trying to save the playlist \"%1\".  You may not have permission to modify this file.").arg(m_currentPlaylistUrl));
		return ;
	}

	// Use the hash that maps "" to playlist items since this list contains the entire playlist item set
	PlaylistItemVector * playlistItemKeys = historyHash.value(QString(), 0);


	QVector<PlaylistItemMetaData*> itemMetaDataVector;
	foreach (long key, *playlistItemKeys) {
		itemMetaDataVector.push_back(&playlistItemMetaDataHash[key]);
	}

	PlaylistWriteFunctor writeFunctor(itemMetaDataVector.begin(), itemMetaDataVector.end(), playlistModel->playlistDesc());


	QXmlPlaylistHandler::writePlaylist(&qfile, writeFunctor);
	this->ui->statusbar->showMessage ( QString ( "Saved preset playlist \"%1\" successfully." ).arg ( m_currentPlaylistUrl ), 4000 );
	this->ui->presetPlayListDockWidget->setWindowModified ( false );

}
void QProjectM_MainWindow::updatePlaylistUrl(const QString & url = QString()) {

	m_currentPlaylistUrl = url;

	if (url == QString()) {
		ui->presetPlayListDockWidget->setWindowTitle ( "Preset Playlist - Untitled [*]" );
		ui->presetSavePushButton->setEnabled(false);
	}
	else if (QFileInfo(url).isDir())  {
		ui->presetPlayListDockWidget->setWindowTitle
				( QString ( "Preset Directory - %1 [*]" ).arg ( url ) );
		ui->presetSavePushButton->setEnabled(true);
	}
	else {
		ui->presetPlayListDockWidget->setWindowTitle
				( QString ( "Preset Playlist - %1 [*]" ).arg ( QFileInfo(url).fileName() ) );
		ui->presetSavePushButton->setEnabled(true);
	}

	ui->presetPlayListDockWidget->setWindowModified ( false );
}



void QProjectM_MainWindow::savePlaylistAsDialog()
{

	m_QPlaylistFileDialog->setAllowDirectorySelect(false);
	m_QPlaylistFileDialog->setAllowFileSelect(true);
	m_QPlaylistFileDialog->setPlaylistSaveMode(true);

	if ( m_QPlaylistFileDialog->exec() ) {

		const QStringList & files = m_QPlaylistFileDialog->selectedFiles();

		if (files.empty())
			return;

		QString url = files[0];

		if (url != QString()) {
			updatePlaylistUrl(url);
			savePlaylist();
		}

	}
}


void QProjectM_MainWindow::savePlaylistButtonClick()
{

	if (m_currentPlaylistUrl == QString() || QFileInfo(m_currentPlaylistUrl).isDir())
		return savePlaylistAsDialog();
	else {
		savePlaylist();
	}
}

void QProjectM_MainWindow::openPlaylistDialog()
{
	m_QPlaylistFileDialog->setAllowDirectorySelect(true);
	m_QPlaylistFileDialog->setAllowFileSelect(true);
	m_QPlaylistFileDialog->setPlaylistSaveMode(false);

	if ( m_QPlaylistFileDialog->exec() )
	{

		if (m_QPlaylistFileDialog->selectedFiles().empty())
			return;

		QString searchText = ui->presetSearchBarLineEdit->text();
		clearPlaylist();


		QString url = m_QPlaylistFileDialog->selectedFiles() [0];


		const bool loadedOk = playlistModel->readPlaylist ( url );

		if (!loadedOk) {
			qDebug() << "could not open playlist";
			url = QString();
		}

		qDebug() << "url: " << url;
		updatePlaylistUrl(url);

		copyPlaylist();
		ui->presetSearchBarLineEdit->setText(searchText);
		updateFilteredPlaylist ( ui->presetSearchBarLineEdit->text() );
	}
}

void QProjectM_MainWindow::copyPlaylist()
{
	qprojectMWidget()->seizePresetLock();
	playlistItemMetaDataHash.clear();
	PlaylistItemVector * items = new PlaylistItemVector();

	for ( long i = 0; i < playlistModel->rowCount(); i++ )
	{

		QModelIndex index = playlistModel->index ( i, 0 );

		const QString & url = playlistModel->data ( index,
		                      QPlaylistModel::URLInfoRole ).toString();
		const QString & name = playlistModel->data ( index, Qt::DisplayRole ).toString();
		// projectM 4.x: Ratings removed, use default values
		int rating = 3;
		int breed = 3;
		items->push_back (playlistItemCounter );
		playlistItemMetaDataHash[playlistItemCounter] =
				PlaylistItemMetaData ( url, name, rating, breed, playlistItemCounter );

		playlistItemCounter++;

	}

	historyHash.insert ( QString(), items );

	// projectM 4.x: Use playlist API to get position
	if (playlistModel && playlistModel->playlistHandle()) {
		uint32_t position = projectm_playlist_get_position(playlistModel->playlistHandle());
		*activePresetIndex = position;
	} else {
		activePresetIndex->nullify();
	}

	qprojectMWidget()->releasePresetLock();
}

void QProjectM_MainWindow::removeSelectedPlaylistItems() {
	removePlaylistItems(selectedPlaylistIndexes);
}

void QProjectM_MainWindow::removePlaylistItems(const QModelIndexList & items) {

		qprojectMWidget()->seizePresetLock();

		QMap<int, QModelIndex> sortedItems;
		QList<int> reverseOrderKeys;

		foreach (QModelIndex index, items) {
			sortedItems[index.row()] = index;
		}

		foreach (int key, sortedItems.keys()) {
			reverseOrderKeys.insert(0, key);
		}

		PlaylistItemVector & lastCachedItems = *historyHash[previousFilter];
		assert (lastCachedItems.size() == playlistModel->rowCount());

		QVector<long> zombieItems;

		int i = 0;
		foreach (long id, lastCachedItems) {
			if (sortedItems.contains(i)) {
				zombieItems.push_back(id);
				playlistItemMetaDataHash.remove(id);
				if (activePresetIndex->hasValue() && id == activePresetIndex->value())
					activePresetIndex->nullify();
			}
			i++;
		}

		foreach (QString filter, historyHash.keys()) {

			PlaylistItemVector & cachedItems = *historyHash.value(filter);

			foreach(long id, zombieItems) {

				int index = cachedItems.indexOf(id);
				if (index >= 0)
					cachedItems.remove(index);
			}
		}

		foreach (int key, reverseOrderKeys) {
			playlistModel->removeRow(key);
		}
		qprojectMWidget()->releasePresetLock();
		ui->presetPlayListDockWidget->setWindowModified ( true );
}

void QProjectM_MainWindow::insertPlaylistItem
		(const PlaylistItemMetaData & data, int targetIndex) {

	qprojectMWidget()->seizePresetLock();

	const long targetId = historyHash[previousFilter]->value(targetIndex);

	playlistItemMetaDataHash[data.id] = data;

	foreach(PlaylistItemVector * items, historyHash.values()) {
		int insertIndex = items->indexOf(targetId);

		items->insert(insertIndex, data.id);
	}

	// projectM 4.x: insertRow now takes only index and URL
	playlistModel->insertRow(targetIndex, data.url);

	qprojectMWidget()->releasePresetLock();
}

void QProjectM_MainWindow::refreshPlaylist()
{
	copyPlaylist();

	if (hHeader)
		disconnect(hHeader);

	hHeader = new QHeaderView ( Qt::Horizontal, this );
	vHeader = new QHeaderView ( Qt::Vertical, this );

    hHeader->setSectionsClickable ( false );
	hHeader->setSortIndicatorShown ( false );

	ui->tableView->setVerticalHeader ( vHeader );
	ui->tableView->setHorizontalHeader ( hHeader );

	refreshHeaders();

	vHeader->hide();
}

void QProjectM_MainWindow::about()
{
	QMessageBox::about ( this, tr ( "About projectM-qt and projectM" ),
	                     tr ( "<p><b>projectM-qt</b> provides useful gui extensions to the projectM core library. For problems please email Carmelo Piccione: \n<a href=\"mailto:carmelo.piccione+projectM@gmail.com\"> carmelo.piccione+projectM@gmail.com</a>.</p><p><b>projectM</b> is an advanced opensource music visualizer originally based on Milkdrop but over time has gone above and beyond it. For more info visit us at <a href=\"http://projectm.sf.net\">projectm.sf.net</a> or join #projectM on the freenode IRC network." ) );
}



void QProjectM_MainWindow::hotkeyReference()
{
	if (!m_hotkeyReferenceDialog) {
		m_hotkeyReferenceDialog = new QDialog(this);
		m_hotkeyReferenceDialog->setWindowTitle(tr("Hotkey Reference"));
		m_hotkeyReferenceDialog->setModal(false);

		auto* layout = new QVBoxLayout(m_hotkeyReferenceDialog);

		auto* textBrowser = new QTextBrowser(m_hotkeyReferenceDialog);
		textBrowser->setOpenExternalLinks(true);
		textBrowser->setHtml(tr(
			"<dl>"
			"<dt><b>CTRL-L</b></dt> <dd>Locks / unlocks the active preset</dd>"
			"<dt><b>CTRL-N</b></dt> <dd>Moves to next preset in the playlist </dd>"
			"<dt><b>CTRL-P</b></dt> <dd>Moves to previous preset in the playlist </dd>"
			"<dt><b>CTRL-R</b></dt> <dd>Randomly selects a preset from the playlist </dd>"
			"<dt><b>CTRL-M</b></dt> <dd>Show / hide the menu display</dd>"
			"<dt><b>CTRL-E</b></dt> <dd>Opens the preset editor with the active preset</dd>"
			"<dt><b>CTRL-F</b></dt> <dd>Enables / disables full screen mode</dd>"
			"<dt><b>CTRL-Y</b></dt> <dd>Enables / disables shuffle mode </dd>"
			"<dt><b>CTRL-S</b></dt> <dd>Saves and applies changes to the active preset (only when editing) </dd>"
			"<dt><b>CTRL-B</b></dt> <dd>Shows / hides menu and status bar</dd>"
			"<dt><b>CTRL-H</b></dt> <dd>Shows / hides the preset playlist dock</dd>"
			"<dt><b>CTRL-I</b></dt> <dd>Toggles the preset title on-screen overlay</dd>"
			"<dt><b>F4</b></dt> <dd>Opens projectM settings dialog</dd>"
			"<dt><b>Delete</b></dt> <dd>Removes selected preset(s) from playlist</dd>"
			"</dl>"
			"<p><i>Note: When the visualizer has focus, navigation and toggle keys (N, P, R, L, Y, F, B, M, H, I) also work directly without holding CTRL. Double-click toggles fullscreen, right-click toggles menu bar.</i></p>"
		));
		layout->addWidget(textBrowser);

		auto* closeButton = new QPushButton(tr("Close"), m_hotkeyReferenceDialog);
		connect(closeButton, &QPushButton::clicked, m_hotkeyReferenceDialog, &QDialog::close);
		layout->addWidget(closeButton, 0, Qt::AlignRight);

		m_hotkeyReferenceDialog->resize(450, 420);
	}

	m_hotkeyReferenceDialog->show();
	m_hotkeyReferenceDialog->raise();
	m_hotkeyReferenceDialog->activateWindow();
}

void QProjectM_MainWindow::openSettingsDialog() {
	if (configDialog) {
		configDialog->show();
		configDialog->raise();
		configDialog->activateWindow();
	}
}

void QProjectM_MainWindow::aboutQt() {
	QApplication::aboutQt();
}

void QProjectM_MainWindow::createActions()
{

	connect ( ui->actionExit, SIGNAL ( triggered() ), this, SLOT ( close() ) );
	connect ( ui->actionAddPresets, SIGNAL ( triggered() ), this, SLOT ( addPresetsDialog() ) );
	connect ( ui->actionOpen_Play_List, SIGNAL ( triggered() ), this, SLOT ( openPlaylistDialog() ) );
	connect ( ui->actionSave_play_list, SIGNAL ( triggered() ), this, SLOT ( savePlaylistButtonClick() ) );
	connect ( ui->actionSave_play_list_as, SIGNAL ( triggered() ), this, SLOT ( savePlaylistAsDialog() ) );
	connect ( ui->actionAbout_projectM, SIGNAL ( triggered() ), this, SLOT ( about() ) );
	connect ( ui->actionConfigure_projectM, SIGNAL ( triggered() ), this, SLOT (openSettingsDialog()) );
	connect ( ui->actionAbout_Qt, SIGNAL(triggered()), this, SLOT(aboutQt()));
	connect ( ui->actionHotkey_Reference, SIGNAL(triggered()), this, SLOT(hotkeyReference()));

	connect (ui->actionRemove_selection, SIGNAL(triggered()), this, SLOT(removeSelectedPlaylistItems()));
	connect (ui->actionInsert_presets, SIGNAL(triggered()), this, SLOT(insertPresetsDialog()));
	connect (ui->actionEdit_this_preset, SIGNAL(triggered()), this, SLOT(openPresetEditorDialogForSelectedPreset()));
	connect (ui->actionHard_cut_to_this_preset, SIGNAL(triggered()), this, SLOT(presetHardCut()));
	connect (ui->actionSoft_cut_to_this_preset, SIGNAL(triggered()), this, SLOT(presetSoftCut()));

	connect (ui->actionToggleMenuBar, SIGNAL(triggered(bool)), this, SLOT(setMenuBarVisible(bool)));
	connect (ui->actionToggleStatusBar, SIGNAL(triggered(bool)), this, SLOT(setStatusBarVisible(bool)));
	connect (ui->actionTogglePlaylistDock, SIGNAL(triggered(bool)), this, SLOT(setPlaylistDockVisible(bool)));
	connect (ui->presetPlayListDockWidget, &QDockWidget::visibilityChanged, this, [this](bool visible) {
		if (m_isClosing) return;
		if (ui->actionTogglePlaylistDock && ui->actionTogglePlaylistDock->isChecked() != visible) {
			ui->actionTogglePlaylistDock->setChecked(visible);
		}
		QSettings settings("projectM", "qprojectM");
		settings.setValue("showPlaylistDock", visible);
	});

	connect (ui->actionTogglePlayerDock, SIGNAL(triggered(bool)), this, SLOT(setPlayerDockVisible(bool)));
	connect (ui->playerDockWidget, &QDockWidget::visibilityChanged, this, [this](bool visible) {
		if (m_isClosing) return;
		if (ui->actionTogglePlayerDock && ui->actionTogglePlayerDock->isChecked() != visible) {
			ui->actionTogglePlayerDock->setChecked(visible);
		}
		QSettings settings("projectM", "qprojectM");
		settings.setValue("showPlayerDock", visible);
	});

	connect (ui->actionToggleEditorDock, SIGNAL(triggered(bool)), this, SLOT(setEditorDockVisible(bool)));
	connect (ui->editorDockWidget, &QDockWidget::visibilityChanged, this, [this](bool visible) {
		if (m_isClosing) return;
		if (ui->actionToggleEditorDock && ui->actionToggleEditorDock->isChecked() != visible) {
			ui->actionToggleEditorDock->setChecked(visible);
		}
		QSettings settings("projectM", "qprojectM");
		settings.setValue("showEditorDock", visible);
	});

	connect (ui->applyToViewerPushButton, &QPushButton::clicked, this, &QProjectM_MainWindow::applyEditorPresetToViewer);
	connect (ui->savePresetPushButton, &QPushButton::clicked, this, [this]() { saveEditorPreset(); });
	connect (ui->saveAsPresetPushButton, &QPushButton::clicked, this, &QProjectM_MainWindow::saveAsEditorPreset);
	connect (ui->revertPresetPushButton, &QPushButton::clicked, this, &QProjectM_MainWindow::revertEditorPreset);
	connect (ui->editorSettingsPushButton, &QPushButton::clicked, this, &QProjectM_MainWindow::openEditorSettingsDialog);
	connect (ui->actionConfigure_editor, &QAction::triggered, this, &QProjectM_MainWindow::openEditorSettingsDialog);

	connect (ui->editorTextEdit, &QPresetTextEdit::applyRequested, this, &QProjectM_MainWindow::applyEditorPresetToViewer);
	connect (ui->editorTextEdit, &QPresetTextEdit::saveRequested, this, [this]() { saveEditorPreset(); });
	connect (ui->editorTextEdit, &QPlainTextEdit::modificationChanged, this, [this](bool modified) {
		ui->editorDockWidget->setWindowModified(modified);
	});

	connect (ui->prevPresetPushButton, &QPushButton::clicked, this, &QProjectM_MainWindow::playPreviousPreset);
	connect (ui->pausePushButton, &QPushButton::clicked, this, &QProjectM_MainWindow::togglePause);
	connect (ui->nextPresetPushButton, &QPushButton::clicked, this, &QProjectM_MainWindow::playNextPreset);
	connect (ui->shufflePushButton, &QPushButton::clicked, this, &QProjectM_MainWindow::toggleShuffle);
}


void QProjectM_MainWindow::presetHardCut() {
	if (selectedPlaylistIndexes.empty())
		return;

	// Defer to paintGL where GL context is current (preset loading compiles shaders)
	if (playlistModel && playlistModel->playlistHandle()) {
		auto* playlist = playlistModel->playlistHandle();
		uint32_t row = static_cast<uint32_t>(selectedPlaylistIndexes[0].row());
		char* fn = projectm_playlist_item(playlist, row);
		if (fn) {
			QString name = QFileInfo(QString::fromUtf8(fn)).fileName();
			if (name.endsWith(".milk", Qt::CaseInsensitive)) name.chop(5);
			if (ui->currentPresetLabel) ui->currentPresetLabel->setText(name);
			projectm_playlist_free_string(fn);
		}
		playlistModel->setLoadingRow(static_cast<int>(row));
		auto* model = playlistModel;
		qprojectMWidget()->queueGLOperation([model, playlist, row]() {
			projectm_playlist_set_position(playlist, row, true);
			QMetaObject::invokeMethod(model, "clearLoadingRow", Qt::QueuedConnection);
		});
	}
}


void QProjectM_MainWindow::presetSoftCut() {
	if (selectedPlaylistIndexes.empty())
		return;

	// Defer to paintGL where GL context is current (preset loading compiles shaders)
	if (playlistModel && playlistModel->playlistHandle()) {
		auto* playlist = playlistModel->playlistHandle();
		uint32_t row = static_cast<uint32_t>(selectedPlaylistIndexes[0].row());
		char* fn = projectm_playlist_item(playlist, row);
		if (fn) {
			QString name = QFileInfo(QString::fromUtf8(fn)).fileName();
			if (name.endsWith(".milk", Qt::CaseInsensitive)) name.chop(5);
			if (ui->currentPresetLabel) ui->currentPresetLabel->setText(name);
			projectm_playlist_free_string(fn);
		}
		playlistModel->setLoadingRow(static_cast<int>(row));
		auto* model = playlistModel;
		qprojectMWidget()->queueGLOperation([model, playlist, row]() {
			projectm_playlist_set_position(playlist, row, false);
			QMetaObject::invokeMethod(model, "clearLoadingRow", Qt::QueuedConnection);
		});
	}
}

void QProjectM_MainWindow::setShuffleEnabled(int state) {
	bool enabled = (state == Qt::Checked);
	if (playlistModel && playlistModel->playlistHandle()) {
		projectm_playlist_set_shuffle(playlistModel->playlistHandle(), enabled);
	}
	if (ui->shuffleEnabledCheckBox && (ui->shuffleEnabledCheckBox->checkState() == Qt::Checked) != enabled) {
		QSignalBlocker blocker(ui->shuffleEnabledCheckBox);
		ui->shuffleEnabledCheckBox->setCheckState(enabled ? Qt::Checked : Qt::Unchecked);
	}
	if (ui->shufflePushButton && ui->shufflePushButton->isChecked() != enabled) {
		QSignalBlocker blocker(ui->shufflePushButton);
		ui->shufflePushButton->setChecked(enabled);
	}
	QSettings settings("projectM", "qprojectM");
	settings.setValue("playlistShuffle", enabled);
}


void QProjectM_MainWindow::openPresetEditorDialogForSelectedPreset() {

	if (selectedPlaylistIndexes.empty())
		return;

	int row = selectedPlaylistIndexes[0].row();
	if (playlistModel && playlistModel->playlistHandle()) {
		char* fn = projectm_playlist_item(playlistModel->playlistHandle(), static_cast<uint32_t>(row));
		if (fn) {
			QString path = QString::fromUtf8(fn);
			projectm_playlist_free_string(fn);
			setEditorDockVisible(true);
			openPresetInEditor(path, row);
			m_QProjectMWidget->setPresetLock(1);
			return;
		}
	}
	openPresetEditorDialog(row);
}

void QProjectM_MainWindow::registerSettingsAction(QAction * action) {
	ui->menuSettings->addAction(action);
}

void QProjectM_MainWindow::unregisterSettingsAction(QAction * action) {
	ui->menuSettings->removeAction(action);
}

void QProjectM_MainWindow::createMenus()
{

	playlistContextMenu = new QMenu("Playlist Actions", this);
	playlistContextMenu->addAction(ui->actionEdit_this_preset);

	playlistContextMenu->addAction(ui->actionInsert_presets);
	playlistContextMenu->addAction(ui->actionRemove_selection);

	playlistContextMenu->addAction(ui->actionHard_cut_to_this_preset);
	playlistContextMenu->addAction(ui->actionSoft_cut_to_this_preset);
}



void QProjectM_MainWindow::createToolBars()
{

}

void QProjectM_MainWindow::createStatusBar()
{
	statusBar()->showMessage ( tr ( "Welcome to projectM!" ) );
}

void QProjectM_MainWindow::readSettings()
{
	// The settings exclusively due to qprojectM
	QSettings settings ( "projectM", "qprojectM" );

	if (settings.contains("geometry")) {
		restoreGeometry(settings.value("geometry").toByteArray());
	} else {
		QPoint pos = settings.value ( "pos", QPoint ( 200, 200 ) ).toPoint();
		QSize size = settings.value ( "size", QSize ( 1024, 768 ) ).toSize();
		move ( pos );
		resize ( size );
	}

	if (settings.contains("windowState")) {
		restoreState(settings.value("windowState").toByteArray());
	}

	// Load up where the playlist file dialog last was visited last time
	m_QPlaylistFileDialog->setDirectory
	( settings.value ( "playlistPath", m_QPlaylistFileDialog->directory().absolutePath() ).toString() );

	bool showMenuBar = settings.value("showMenuBar", true).toBool();
	bool showStatusBar = settings.value("showStatusBar", true).toBool();
	bool showPlaylist = settings.value("showPlaylistDock", false).toBool();
	bool showPlayer = settings.value("showPlayerDock", true).toBool();
	bool showEditor = settings.value("showEditorDock", false).toBool();

	setMenuBarVisible(showMenuBar);
	setStatusBarVisible(showStatusBar);
	setPlaylistDockVisible(showPlaylist);
	setPlayerDockVisible(showPlayer);
	setEditorDockVisible(showEditor);

	QString defaultFontFamily = QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
	QString editorFontFamily = settings.value("EditorFontFamily", defaultFontFamily).toString();
	int editorFontSize = settings.value("EditorFontSize", 10).toInt();
	bool editorLineWrap = settings.value("EditorLineWrap", true).toBool();
	int editorTabWidth = settings.value("EditorTabWidth", 4).toInt();
	if (ui->editorTextEdit) {
		ui->editorTextEdit->setEditorFont(QFont(editorFontFamily, editorFontSize));
		ui->editorTextEdit->setLineWrapMode(editorLineWrap ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
		ui->editorTextEdit->setTabStopDistance(ui->editorTextEdit->fontMetrics().horizontalAdvance(' ') * editorTabWidth);
	}
}

void QProjectM_MainWindow::writeSettings()
{
	QSettings settings ( "projectM", "qprojectM" );
	settings.setValue ( "pos", pos() );
	settings.setValue ( "size", size() );
	settings.setValue ( "geometry", saveGeometry() );
	settings.setValue ( "windowState", saveState() );
	settings.setValue ( "playlistPath", m_QPlaylistFileDialog->directory().absolutePath() );

	if (m_currentPlaylistUrl != QString())
		settings.setValue("PlaylistFile", m_currentPlaylistUrl);

	const QPoint playlistPos = ui->presetPlayListDockWidget->pos();
	const bool playlistDocked = !ui->presetPlayListDockWidget->isFloating();

	settings.setValue("playlistDocked", playlistDocked);
	settings.setValue("playlistPos", playlistPos);
	settings.setValue("playlistWindowSize", ui->presetPlayListDockWidget->size());

	settings.setValue("playlistDockLocation", static_cast<int>(this->QMainWindow::dockWidgetArea(ui->presetPlayListDockWidget)));

	settings.setValue("showPresetOverlay", m_QProjectMWidget->overlayEnabled());

	settings.setValue("showMenuBar", ui->actionToggleMenuBar ? ui->actionToggleMenuBar->isChecked() : menuBar()->isVisible());
	settings.setValue("showStatusBar", ui->actionToggleStatusBar ? ui->actionToggleStatusBar->isChecked() : statusBar()->isVisible());
	settings.setValue("showPlaylistDock", ui->actionTogglePlaylistDock ? ui->actionTogglePlaylistDock->isChecked() : !ui->presetPlayListDockWidget->isHidden());
	settings.setValue("showPlayerDock", ui->actionTogglePlayerDock ? ui->actionTogglePlayerDock->isChecked() : !ui->playerDockWidget->isHidden());
	settings.setValue("showEditorDock", ui->actionToggleEditorDock ? ui->actionToggleEditorDock->isChecked() : !ui->editorDockWidget->isHidden());
}

void QProjectM_MainWindow::loadFile ( const QString &fileName, int rating, int breed, const Nullable<int> & row)
{

	const QString & name = strippedName ( fileName );

	PlaylistItemVector * playlistItems = historyHash.value ( QString(), 0 );
	Q_ASSERT ( playlistItems != 0 );

	if (playlistItems->empty())
		ui->presetSavePushButton->setEnabled(true);

	playlistItemMetaDataHash[playlistItemCounter] =
			PlaylistItemMetaData ( fileName, name, rating, breed, playlistItemCounter) ;


	if (row.hasValue())
		playlistItems->insert(row.value(), playlistItemCounter);
	else
		playlistItems->push_back (playlistItemCounter);
	playlistItemCounter++;

}


QString QProjectM_MainWindow::strippedName ( const QString &fullFileName )
{
	return QFileInfo ( fullFileName ).fileName();
}


void QProjectM_MainWindow::updateFilteredPlaylist ( const QString & text )
{


	qprojectMWidget()->seizePresetLock();

	const QString filter = text.toLower();
	// projectM 4.x: Use playlist API to get position
	uint32_t presetIndexBackup = 0;
	bool presetSelected = false;
	if (playlistModel && playlistModel->playlistHandle()) {
		presetIndexBackup = projectm_playlist_get_position(playlistModel->playlistHandle());
		presetSelected = (playlistModel->rowCount() > 0);
	}
	Nullable<unsigned int> activePresetId;

	if (!presetSelected && activePresetIndex->hasValue()) {
		activePresetId =  activePresetIndex->value();
	} else if (presetSelected) {
		const PlaylistItemVector & oldPlaylistItems = *historyHash.value(previousFilter);

		if (presetIndexBackup < static_cast<std::size_t>(oldPlaylistItems.size())) {
			activePresetId = oldPlaylistItems[presetIndexBackup];
		}


	} else {
	}

	QStringList urls;
	int targetRow = -1;
	bool presetExistsWithinFilter = false;

	if ( historyHash.contains ( filter ) )
	{
		const PlaylistItemVector & playlistItems = *historyHash.value ( filter );
		urls.reserve(playlistItems.size());
		for ( PlaylistItemVector::const_iterator pos = playlistItems.begin(); pos != playlistItems.end();++pos )
		{
			const PlaylistItemMetaData & data = playlistItemMetaDataHash[*pos];
			urls.append ( data.url );

			if (activePresetId.hasValue() && data.id == activePresetId.value()) {
				targetRow = urls.size() - 1;
				presetExistsWithinFilter = true;
			}
		}
	}
	else
	{
		const PlaylistItemVector & playlistItems = *historyHash.value ( QString() );
		urls.reserve(playlistItems.size());

		PlaylistItemVector * playlistItems2 = new PlaylistItemVector();
		for ( PlaylistItemVector::const_iterator pos = playlistItems.begin(); pos != playlistItems.end();++pos )
		{
			const PlaylistItemMetaData & data = playlistItemMetaDataHash[*pos];

			if ( ( data.name ).contains ( filter, Qt::CaseInsensitive ) )
			{
				urls.append ( data.url );
				if (activePresetId.hasValue() && data.id == activePresetId.value()) {
					targetRow = urls.size() - 1;
					presetExistsWithinFilter = true;
				}

				playlistItems2->push_back ( *pos );
			}
		}
		historyHash.insert ( filter, playlistItems2 );
	}

	playlistModel->setPlaylistItems(urls);

	if (targetRow >= 0 && playlistModel->playlistHandle()) {
		auto* pl = playlistModel->playlistHandle();
		uint32_t targetPos = static_cast<uint32_t>(targetRow);
		qprojectMWidget()->queueGLOperation([pl, targetPos]() {
			projectm_playlist_set_position(pl, targetPos, false);
		});
	}

	previousFilter = filter;
	qprojectMWidget()->releasePresetLock();
}


void QProjectM_MainWindow::presetRatingChanged( unsigned int index, int rating)
{
	// projectM 4.x: Rating type parameter removed
	PlaylistItemVector & lastCache =  *historyHash[previousFilter];
	const long id = lastCache[index];

	qDebug() << "preset rating changed: " << index << " (rating = " << rating << ")";

	playlistItemMetaDataHash[id].rating = rating;

	ui->presetPlayListDockWidget->setWindowModified ( true );

	playlistModel->notifyDataChanged(index);
}

void QProjectM_MainWindow::handleFailedPresetSwitch(const QString & filename, const QString & message) {
	if (playlistModel) {
		playlistModel->clearLoadingRow();
	}

	// projectM 4.x: Callback now provides filename instead of index
	qDebug() << "handleFailedPresetSwitch";
	const QString status = QString("Error switching to preset %1 (%2)")
	                 .arg(filename).arg(message);

	statusBar()->showMessage ( status );

}

void QProjectM_MainWindow::resizeEvent(QResizeEvent *event) {
	QMainWindow::resizeEvent(event);
	updatePlayerLabelWidth();
}

void QProjectM_MainWindow::updatePlayerLabelWidth() {
	if (!ui || !ui->playerDockWidget || !ui->currentPresetLabel)
		return;

	int dockWidth = ui->playerDockWidget->width();
	int labelWidth = 320;

	if (dockWidth >= 600) {
		labelWidth = dockWidth / 2;
	} else {
		labelWidth = std::min(320, std::max(100, dockWidth - 180));
	}

	ui->currentPresetLabel->setFixedWidth(labelWidth);
}

bool QProjectM_MainWindow::eventFilter(QObject *obj, QEvent *event)
{
	if (ui && obj == ui->playerDockWidget && event->type() == QEvent::Resize) {
		updatePlayerLabelWidth();
		return false;
	}

	if (event->type() == QEvent::MouseButtonDblClick && ((QMouseEvent*)event)->button() == Qt::LeftButton) {
		this->setWindowState ( this->windowState() ^ Qt::WindowFullScreen );
		return true;
	} else if (event->type() == QEvent::MouseButtonPress && ((QMouseEvent*)event)->button() == Qt::RightButton) {
		setMenuVisible(!_menuVisible);
		refreshHeaders();
		return true;
	} else {
		return false;
	}
}
