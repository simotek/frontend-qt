#include "qeditorsettingsdialog.hpp"
#include <QFontDatabase>
#include <QPushButton>
#include <QSettings>

QEditorSettingsDialog::QEditorSettingsDialog(QWidget* parent)
    : QDialog(parent)
{
    m_ui.setupUi(this);

    connect(m_ui.fontComboBox, &QFontComboBox::currentFontChanged, this, &QEditorSettingsDialog::updatePreview);
    connect(m_ui.fontSizeSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, &QEditorSettingsDialog::updatePreview);
    connect(m_ui.tabWidthSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, &QEditorSettingsDialog::updatePreview);
    connect(m_ui.lineWrapCheckBox, &QCheckBox::toggled, this, &QEditorSettingsDialog::updatePreview);

    connect(m_ui.buttonBox, &QDialogButtonBox::clicked, this, &QEditorSettingsDialog::buttonBoxClicked);

    loadSettings();
    updatePreview();
}

QFont QEditorSettingsDialog::editorFont() const
{
    return QFont(m_ui.fontComboBox->currentFont().family(), m_ui.fontSizeSpinBox->value());
}

bool QEditorSettingsDialog::lineWrap() const
{
    return m_ui.lineWrapCheckBox->isChecked();
}

int QEditorSettingsDialog::tabWidth() const
{
    return m_ui.tabWidthSpinBox->value();
}

void QEditorSettingsDialog::updatePreview()
{
    QFont font = editorFont();
    m_ui.previewTextEdit->setFont(font);
    m_ui.previewTextEdit->setLineWrapMode(m_ui.lineWrapCheckBox->isChecked() ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
    m_ui.previewTextEdit->setTabStopDistance(m_ui.previewTextEdit->fontMetrics().horizontalAdvance(' ') * m_ui.tabWidthSpinBox->value());
}

void QEditorSettingsDialog::loadSettings()
{
    QSettings settings("projectM", "qprojectM");
    QString defaultFontFamily = QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
    QString fontFamily = settings.value("EditorFontFamily", defaultFontFamily).toString();
    int fontSize = settings.value("EditorFontSize", 10).toInt();
    bool wrap = settings.value("EditorLineWrap", true).toBool();
    int tabWidth = settings.value("EditorTabWidth", 4).toInt();

    m_ui.fontComboBox->setCurrentFont(QFont(fontFamily));
    m_ui.fontSizeSpinBox->setValue(fontSize);
    m_ui.lineWrapCheckBox->setChecked(wrap);
    m_ui.tabWidthSpinBox->setValue(tabWidth);
}

void QEditorSettingsDialog::saveSettings()
{
    QSettings settings("projectM", "qprojectM");
    settings.setValue("EditorFontFamily", m_ui.fontComboBox->currentFont().family());
    settings.setValue("EditorFontSize", m_ui.fontSizeSpinBox->value());
    settings.setValue("EditorLineWrap", m_ui.lineWrapCheckBox->isChecked());
    settings.setValue("EditorTabWidth", m_ui.tabWidthSpinBox->value());
}

void QEditorSettingsDialog::applySettings()
{
    saveSettings();
    emit settingsApplied(editorFont(), lineWrap(), tabWidth());
}

void QEditorSettingsDialog::buttonBoxClicked(QAbstractButton* button)
{
    auto role = m_ui.buttonBox->buttonRole(button);
    if (role == QDialogButtonBox::AcceptRole)
    {
        applySettings();
        accept();
    }
    else if (role == QDialogButtonBox::ApplyRole)
    {
        applySettings();
    }
    else if (role == QDialogButtonBox::RejectRole)
    {
        reject();
    }
}
