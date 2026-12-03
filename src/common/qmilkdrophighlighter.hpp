#pragma once

#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QRegularExpression>
#include <QVector>

class QMilkdropHighlighter : public QSyntaxHighlighter
{
    Q_OBJECT

public:
    explicit QMilkdropHighlighter(QTextDocument* parent = nullptr, bool isDarkTheme = true);

    void setDarkTheme(bool isDarkTheme);

protected:
    void highlightBlock(const QString& text) override;

private:
    struct HighlightingRule
    {
        QRegularExpression pattern;
        QTextCharFormat format;
    };

    void setupRules(bool isDarkTheme);

    QVector<HighlightingRule> m_highlightingRules;

    QRegularExpression m_commentStartPattern;
    QRegularExpression m_commentEndPattern;
    QTextCharFormat m_multiLineCommentFormat;
    bool m_isDarkTheme{true};
};
