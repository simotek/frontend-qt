#pragma once

#include <QDialog>
#include <QFont>
#include "ui_qeditorsettingsdialog.h"

class QEditorSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit QEditorSettingsDialog(QWidget* parent = nullptr);

    QFont editorFont() const;
    bool lineWrap() const;
    int tabWidth() const;

signals:
    void settingsApplied(const QFont& font, bool lineWrap, int tabWidth);

private slots:
    void updatePreview();
    void applySettings();
    void buttonBoxClicked(QAbstractButton* button);

private:
    void loadSettings();
    void saveSettings();

    Ui::QEditorSettingsDialog m_ui;
};
