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

#include "qpresettextedit.hpp"
#include "qmilkdrophighlighter.hpp"
#include <QFile>
#include <QFontDatabase>
#include <QKeyEvent>
#include <QMessageBox>
#include <QTextStream>

QPresetTextEdit::QPresetTextEdit(QWidget * parent)
    : QPlainTextEdit(parent)
{
    setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    setLineWrapMode(QPlainTextEdit::WidgetWidth);
    setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    setTabStopDistance(fontMetrics().horizontalAdvance(' ') * 4);

    bool isDark = palette().window().color().lightness() < 128;
    m_highlighter = new QMilkdropHighlighter(document(), isDark);
}

void QPresetTextEdit::setEditorFont(const QFont& font) {
    setFont(font);
    setTabStopDistance(fontMetrics().horizontalAdvance(' ') * 4);
}

void QPresetTextEdit::keyPressEvent(QKeyEvent * e) {
    if (e->key() == Qt::Key_Tab && e->modifiers() == Qt::NoModifier) {
        insertPlainText("    ");
        e->accept();
        return;
    }
    QPlainTextEdit::keyPressEvent(e);
}

void QPresetTextEdit::keyReleaseEvent(QKeyEvent * e) {
    if (e->modifiers() & Qt::ControlModifier) {
        if (e->key() == Qt::Key_S) {
            emit saveRequested();
            e->accept();
            return;
        } else if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
            emit applyRequested();
            e->accept();
            return;
        }
    }
    QPlainTextEdit::keyReleaseEvent(e);
}

bool QPresetTextEdit::loadPresetText(const QString& url) {
    QFile qfile(url);
    if (!qfile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("Preset File Error"),
            tr("There was a problem trying to open the preset \"%1\". The file may no longer exist or you may not have permission to read the file.").arg(url));
        return false;
    }

    QTextStream in(&qfile);
    setPlainText(in.readAll());
    document()->setModified(false);
    return true;
}

bool QPresetTextEdit::savePresetText(const QString& url) {
    QFile qfile(url);
    if (!qfile.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        QMessageBox::warning(this, tr("Preset File Error"),
            tr("There was a problem trying to save the preset \"%1\". You may not have permission to write to the file.").arg(url));
        return false;
    }

    QTextStream out(&qfile);
    out << toPlainText();
    out.flush();
    document()->setModified(false);
    return true;
}
