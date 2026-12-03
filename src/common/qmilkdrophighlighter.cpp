#include "qmilkdrophighlighter.hpp"

#include <QColor>
#include <QFont>

QMilkdropHighlighter::QMilkdropHighlighter(QTextDocument* parent, bool isDarkTheme)
    : QSyntaxHighlighter(parent)
    , m_isDarkTheme(isDarkTheme)
{
    setupRules(m_isDarkTheme);
}

void QMilkdropHighlighter::setDarkTheme(bool isDarkTheme)
{
    m_isDarkTheme = isDarkTheme;
    setupRules(m_isDarkTheme);
    rehighlight();
}

void QMilkdropHighlighter::setupRules(bool isDarkTheme)
{
    m_highlightingRules.clear();

    // Palette definition based on theme
    QColor const sectionColor = isDarkTheme ? QColor(197, 134, 192) : QColor(140, 40, 140);   // Magenta/Purple
    QColor const keyColor = isDarkTheme ? QColor(156, 220, 254) : QColor(0, 90, 170);          // Sky/Steel Blue
    QColor const hlslKeywordColor = isDarkTheme ? QColor(86, 156, 214) : QColor(0, 0, 220);    // Deep/Bright Blue
    QColor const functionColor = isDarkTheme ? QColor(220, 220, 170) : QColor(125, 85, 30);    // Gold/Ochre
    QColor const variableColor = isDarkTheme ? QColor(79, 193, 255) : QColor(0, 130, 130);     // Cyan/Teal
    QColor const numberColor = isDarkTheme ? QColor(181, 206, 168) : QColor(180, 80, 0);       // Mint/Brown-Orange
    QColor const stringColor = isDarkTheme ? QColor(206, 145, 120) : QColor(160, 30, 30);      // Salmon/Crimson
    QColor const commentColor = isDarkTheme ? QColor(106, 153, 85) : QColor(0, 128, 0);        // Forest Green

    // 1. Numbers (integers, floats, scientific notation, hex)
    QTextCharFormat numberFormat;
    numberFormat.setForeground(numberColor);
    m_highlightingRules.append({
        QRegularExpression(QStringLiteral("\\b(0x[0-9a-fA-F]+|[0-9]+(\\.[0-9]+)?([eE][+-]?[0-9]+)?)\\b")),
        numberFormat
    });

    // 2. Strings ("...")
    QTextCharFormat stringFormat;
    stringFormat.setForeground(stringColor);
    m_highlightingRules.append({
        QRegularExpression(QStringLiteral("\"[^\"\\\\]*(\\\\.[^\"\\\\]*)*\"")),
        stringFormat
    });

    // 3. Built-in Variables (Milkdrop & projectM expressions)
    QTextCharFormat variableFormat;
    variableFormat.setForeground(variableColor);
    m_highlightingRules.append({
        QRegularExpression(QStringLiteral("\\b(zoom|zoomexp|rot|warp|cx|cy|dx|dy|sx|sy|time|fps|frame|decay|progress|"
                                          "bass|mid|treb|bass_att|mid_att|treb_att|wave_a|wave_r|wave_g|wave_b|wave_x|wave_y|"
                                          "wave_mystery|wave_mode|wave_usedots|wave_thick|wave_additive|wave_brighten|"
                                          "ob_size|ob_r|ob_g|ob_b|ob_a|ib_size|ib_r|ib_g|ib_b|ib_a|mv_x|mv_y|mv_dx|mv_dy|"
                                          "mv_l|mv_r|mv_g|mv_b|mv_a|echo_zoom|echo_alpha|echo_orient|darken_center|gamma|"
                                          "wrap|invert|brighten|darken|solarize|meshx|meshy|pixelsx|pixelsy|aspectx|aspecty|"
                                          "blur[1-3]_(min|max)|blur1_edge_darken|rad|ang|sample|value1|value2|x|y|sides|"
                                          "textured|instance|num_inst|additive|thick|r|g|b|a|r2|g2|b2|a2|border_r|border_g|"
                                          "border_b|border_a|tex_ang|tex_zoom|q([1-9]|[12][0-9]|3[0-2])|t([1-8]))\\b")),
        variableFormat
    });

    // 4. Built-in Math and Flow Functions
    QTextCharFormat functionFormat;
    functionFormat.setForeground(functionColor);
    functionFormat.setFontWeight(QFont::Bold);
    m_highlightingRules.append({
        QRegularExpression(QStringLiteral("\\b(sin|cos|tan|asin|acos|atan|atan2|sqr|sqrt|pow|exp|log|log10|abs|min|max|"
                                          "sign|rand|floor|int|ceil|invsqrt|sigmoid|band|bor|bnot|equal|above|below|assign|"
                                          "if|loop|while|exec[23]|megabuf|gmegabuf|freembuf|memcpy|memset)\\b")),
        functionFormat
    });

    // 5. HLSL Types and Shader Intrinsics
    QTextCharFormat hlslFormat;
    hlslFormat.setForeground(hlslKeywordColor);
    hlslFormat.setFontWeight(QFont::Bold);
    m_highlightingRules.append({
        QRegularExpression(QStringLiteral("\\b(shader_body|tex2D|tex3D|lerp|saturate|clamp|dot|cross|normalize|length|"
                                          "distance|mul|reflect|refract|fmod|frac|step|smoothstep|ddx|ddy|return|static|"
                                          "const|void|struct|cbuffer|float[1-4]?|float[2-4]x[2-4]|int[1-4]?|bool[1-4]?|"
                                          "sampler[1-3]?D?|sampler_main|sampler_fw_main|sampler_pw_main|"
                                          "sampler_noise_[a-z0-9_]+|GetBlur[1-3]|GetPixel)\\b")),
        hlslFormat
    });

    // 6. Preset Keys (Left-hand side of '=' statements: e.g. per_frame_1, warp_1, fDecay)
    QTextCharFormat keyFormat;
    keyFormat.setForeground(keyColor);
    keyFormat.setFontWeight(QFont::Bold);
    m_highlightingRules.append({
        QRegularExpression(QStringLiteral("^[a-zA-Z0-9_]+(?=\\s*=)")),
        keyFormat
    });

    // 7. Section Headers: e.g. [preset00]
    QTextCharFormat sectionFormat;
    sectionFormat.setForeground(sectionColor);
    sectionFormat.setFontWeight(QFont::Bold);
    m_highlightingRules.append({
        QRegularExpression(QStringLiteral("^\\[[^\\]]+\\]")),
        sectionFormat
    });

    // 8. Single-line Comments (// ... or ; ...)
    QTextCharFormat singleLineCommentFormat;
    singleLineCommentFormat.setForeground(commentColor);
    singleLineCommentFormat.setFontItalic(true);
    m_highlightingRules.append({
        QRegularExpression(QStringLiteral("(//.*$|^;.*$)")),
        singleLineCommentFormat
    });

    // 9. Multi-line Comments (/* ... */)
    m_multiLineCommentFormat.setForeground(commentColor);
    m_multiLineCommentFormat.setFontItalic(true);
    m_commentStartPattern = QRegularExpression(QStringLiteral("/\\*"));
    m_commentEndPattern = QRegularExpression(QStringLiteral("\\*/"));
}

void QMilkdropHighlighter::highlightBlock(const QString& text)
{
    // Apply standard regex rules
    for (const auto& rule : m_highlightingRules)
    {
        QRegularExpressionMatchIterator matchIterator = rule.pattern.globalMatch(text);
        while (matchIterator.hasNext())
        {
            QRegularExpressionMatch match = matchIterator.next();
            setFormat(match.capturedStart(), match.capturedLength(), rule.format);
        }
    }

    // Apply multi-line comment state handling
    setCurrentBlockState(0);

    int startIndex = 0;
    if (previousBlockState() != 1)
    {
        startIndex = text.indexOf(m_commentStartPattern);
    }

    while (startIndex >= 0)
    {
        QRegularExpressionMatch match = m_commentEndPattern.match(text, startIndex);
        int endIndex = match.capturedStart();
        int commentLength = 0;
        if (endIndex == -1)
        {
            setCurrentBlockState(1);
            commentLength = text.length() - startIndex;
        }
        else
        {
            commentLength = endIndex - startIndex + match.capturedLength();
        }
        setFormat(startIndex, commentLength, m_multiLineCommentFormat);
        startIndex = text.indexOf(m_commentStartPattern, startIndex + commentLength);
    }
}
