#include "apptheme.h"

#include <QApplication>
#include <QStyleHints>

namespace {

QString buildStyleSheet(bool isDark)
{
    struct Palette {
        const char *window;
        const char *rail;
        const char *surface;
        const char *surfaceAlt;
        const char *surfaceHigh;
        const char *onSurface;
        const char *muted;
        const char *outline;
        const char *primary;
        const char *onPrimary;
        const char *primaryContainer;
        const char *onPrimaryContainer;
        const char *record;
        const char *recordHover;
        const char *recordContainer;
        const char *onRecordContainer;
        const char *error;
        const char *errorContainer;
        const char *success;
        const char *selection;
        const char *hover;
        const char *focus;
        const char *scroll;
        const char *input;
        const char *divider;
    };

    const Palette light{
        "#F3F7F8", "#E8EFF0", "#FFFFFF", "#EDF4F4", "#F8FAFA",
        "#172326", "#62727A", "#D3DEE0", "#0B6B5F", "#FFFFFF",
        "#D4EEE8", "#063D36", "#C93450", "#B32640", "#FFE4E9",
        "#77172B", "#B3261E", "#FCE8E6", "#287A58", "#DCF0EB",
        "#E1EAEB", "#3E8C83", "#C3D0D2", "#F8FAFA", "#E3EBEC"
    };
    const Palette darkColors{
        "#0E1517", "#141D20", "#192327", "#202C30", "#243136",
        "#E7F0F1", "#9FB0B5", "#34474C", "#79D8C7", "#003A33",
        "#174A43", "#B8F0E6", "#FFB2C0", "#FFC5D1", "#4C202A",
        "#FFD8DF", "#FFB4AB", "#4B1E1D", "#78D6AE", "#244740",
        "#253438", "#8DE0D1", "#45595E", "#141D20", "#29383C"
    };
    const Palette &c = isDark ? darkColors : light;

    QString style = QStringLiteral(R"QSS(
QMainWindow,
QWidget#centralwidget,
QWidget#contentWorkspace,
QStackedWidget#mainPageStack,
QWidget#homePage,
QWidget#scriptsPage,
QWidget#activityPage {
    background: @window;
    color: @onSurface;
}

QWidget {
    color: @onSurface;
    font-family: "Segoe UI Variable", "Microsoft YaHei UI", "Microsoft YaHei", "Segoe UI";
    font-size: 13px;
}

QFrame#navigationRail {
    background: @rail;
    border: none;
    border-right: 1px solid @divider;
}

QLabel#brandLabel {
    background: @primary;
    color: @onPrimary;
    border-radius: 14px;
    font-size: 21px;
    font-weight: 700;
}

QToolButton#homePageButton,
QToolButton#scriptsPageButton,
QToolButton#activityPageButton {
    border: none;
    border-radius: 14px;
    color: @muted;
    padding: 6px 4px;
    font-size: 12px;
}

QToolButton#homePageButton:hover,
QToolButton#scriptsPageButton:hover,
QToolButton#activityPageButton:hover {
    background: @hover;
    color: @onSurface;
}

QToolButton#homePageButton:checked,
QToolButton#scriptsPageButton:checked,
QToolButton#activityPageButton:checked {
    background: @primaryContainer;
    color: @onPrimaryContainer;
    font-weight: 600;
}

QLabel#versionLabel {
    color: @muted;
    font-size: 11px;
}

QLabel#pageTitleLabel {
    color: @onSurface;
    font-size: 21px;
    font-weight: 650;
}

QLabel#pageSubtitleLabel,
QLabel#scriptsSubtitleLabel,
QLabel#activitySubtitleLabel,
QLabel#stageDescriptionLabel,
QLabel#privacyHintLabel,
QLabel#scriptDetailMetaLabel,
QLabel#scriptEmptyDescriptionLabel,
QLabel#recentScriptsValueLabel {
    color: @muted;
}

QLabel#shortcutHintLabel,
QLabel#homeModeHintLabel {
    color: @muted;
    font-size: 11px;
    background: @surfaceAlt;
    border-radius: 9px;
    padding: 5px 8px;
}

QLabel#privacyHintLabel {
    font-size: 11px;
}

QFrame#operatingStatusBadge {
    background: @surfaceAlt;
    border-radius: 12px;
}

QFrame#operatingStatusBadge[state="recording"] {
    background: @recordContainer;
}

QFrame#operatingStatusBadge[state="playing"] {
    background: @primaryContainer;
}

QFrame#operatingStatusBadge[state="paused"] {
    background: @surfaceHigh;
}

QFrame#operatingStatusBadge[state="error"] {
    background: @errorContainer;
}

QLabel#operatingStatusLabel {
    color: @onSurface;
    font-size: 12px;
    font-weight: 600;
}

QLabel#operatingStatusDot {
    background: @success;
    border-radius: 4px;
}

QFrame#operatingStatusBadge[state="recording"] QLabel#operatingStatusDot {
    background: @record;
}

QFrame#operatingStatusBadge[state="playing"] QLabel#operatingStatusDot {
    background: @primary;
}

QFrame#operatingStatusBadge[state="paused"] QLabel#operatingStatusDot {
    background: @muted;
}

QFrame#operatingStatusBadge[state="error"] QLabel#operatingStatusDot {
    background: @error;
}

QFrame#inlineMessageBanner {
    background: @primaryContainer;
    border: 1px solid transparent;
    border-radius: 12px;
}

QFrame#inlineMessageBanner[severity="error"] {
    background: @errorContainer;
    border-color: @error;
}

QLabel#messageBannerLabel {
    color: @onSurface;
}

QToolButton#dismissMessageButton {
    color: @muted;
    border: none;
    border-radius: 8px;
    padding: 5px 8px;
}

QToolButton#dismissMessageButton:hover {
    background: @hover;
    color: @onSurface;
}

QFrame#stageCard {
    background: @surface;
    border: 1px solid @outline;
    border-radius: 16px;
}

QFrame#modeSwitchFrame {
    background: @surfaceAlt;
    border-radius: 12px;
}

QToolButton#recordModeButton,
QToolButton#playbackModeButton {
    border: none;
    border-radius: 9px;
    color: @muted;
    padding: 6px 12px;
    font-weight: 600;
}

QToolButton#recordModeButton:hover,
QToolButton#playbackModeButton:hover {
    background: @hover;
    color: @onSurface;
}

QToolButton#recordModeButton:checked,
QToolButton#playbackModeButton:checked {
    background: @surface;
    color: @onSurface;
}

QLabel#stageTitleLabel {
    color: @onSurface;
    font-size: 27px;
    font-weight: 680;
}

QFrame#contextStrip {
    background: @surfaceAlt;
    border-radius: 12px;
}

QLabel#contextSummaryLabel {
    color: @onSurface;
    font-size: 12px;
    font-weight: 600;
}

QToolButton#advancedOptionsButton,
QToolButton#manageScriptsButton,
QToolButton#refreshWindowButton,
QToolButton#openScriptsButton,
QToolButton#clearActivityButton,
QToolButton#emptyRecordButton {
    background: transparent;
    border: 1px solid @outline;
    border-radius: 9px;
    color: @onSurface;
    padding: 6px 10px;
}

QToolButton#advancedOptionsButton:hover,
QToolButton#manageScriptsButton:hover,
QToolButton#refreshWindowButton:hover,
QToolButton#openScriptsButton:hover,
QToolButton#clearActivityButton:hover,
QToolButton#emptyRecordButton:hover {
    background: @hover;
    border-color: @focus;
}

QToolButton#advancedOptionsButton:checked {
    background: @primaryContainer;
    border-color: transparent;
    color: @onPrimaryContainer;
}

QPushButton {
    background: @surfaceHigh;
    border: 1px solid @outline;
    border-radius: 11px;
    color: @onSurface;
    padding: 9px 14px;
    font-weight: 550;
}

QPushButton:hover {
    background: @hover;
    border-color: @focus;
}

QPushButton:pressed {
    background: @surfaceAlt;
}

QPushButton:focus {
    border: 2px solid @focus;
}

QPushButton:disabled {
    background: @surfaceAlt;
    border-color: @divider;
    color: @muted;
}

QPushButton[role="primary"] {
    background: @primary;
    border: 1px solid @primary;
    color: @onPrimary;
}

QPushButton[role="primary"]:hover {
    background: @onPrimaryContainer;
    border-color: @onPrimaryContainer;
    color: @surface;
}

QPushButton[role="primary"]:disabled {
    background: @surfaceAlt;
    border-color: @divider;
    color: @muted;
}

QPushButton[role="record"] {
    background: #B72B46;
    border: 1px solid #B72B46;
    color: #FFFFFF;
}

QPushButton[role="record"]:hover {
    background: #A31D38;
    border-color: #A31D38;
}

QPushButton[role="danger"] {
    background: @errorContainer;
    border: 1px solid @error;
    color: @error;
}

QPushButton[role="danger"]:hover {
    background: @error;
    color: @surface;
}

QPushButton[role="tonal"] {
    background: @primaryContainer;
    border-color: transparent;
    color: @onPrimaryContainer;
}

QPushButton[role="tonal"]:hover {
    background: @selection;
    border-color: @focus;
}

QPushButton[role="ghost"] {
    background: transparent;
    border-color: transparent;
}

QPushButton[role="ghost"]:hover {
    background: @hover;
}

QFrame#advancedOptionsPanel {
    background: @surfaceAlt;
    border-radius: 12px;
}

QLabel#advancedTitleLabel,
QLabel#scriptLibraryTitleLabel,
QLabel#scriptsTitleLabel,
QLabel#activityTitleLabel {
    color: @onSurface;
    font-size: 15px;
    font-weight: 650;
}

QComboBox,
QDoubleSpinBox,
QSpinBox,
QLineEdit {
    background: @input;
    border: 1px solid @outline;
    border-radius: 9px;
    color: @onSurface;
    padding: 7px 10px;
    min-height: 24px;
    selection-background-color: @primary;
    selection-color: @onPrimary;
}

QComboBox:hover,
QDoubleSpinBox:hover,
QSpinBox:hover,
QLineEdit:hover {
    border-color: @focus;
}

QComboBox:focus,
QDoubleSpinBox:focus,
QSpinBox:focus,
QLineEdit:focus {
    border: 2px solid @focus;
}

QComboBox::drop-down,
QDoubleSpinBox::up-button,
QDoubleSpinBox::down-button,
QSpinBox::up-button,
QSpinBox::down-button {
    border: none;
    background: transparent;
    width: 20px;
}

QComboBox QAbstractItemView {
    background: @surface;
    border: 1px solid @outline;
    color: @onSurface;
    selection-background-color: @primaryContainer;
    selection-color: @onPrimaryContainer;
    outline: none;
}

QCheckBox {
    color: @onSurface;
    spacing: 8px;
}

QCheckBox::indicator {
    width: 18px;
    height: 18px;
    border: 1px solid @outline;
    border-radius: 5px;
    background: @input;
}

QCheckBox::indicator:checked {
    background: @primary;
    border-color: @primary;
}

QProgressBar {
    background: @surfaceAlt;
    border: none;
    border-radius: 5px;
    color: @onSurface;
    height: 10px;
    text-align: center;
    font-size: 10px;
}

QProgressBar::chunk {
    background: @primary;
    border-radius: 5px;
}

QFrame#recentScriptsStrip {
    background: transparent;
    border: none;
}

QLabel#recentScriptsTitleLabel {
    color: @onSurface;
    font-weight: 600;
}

QFrame#scriptLibraryPanel,
QFrame#scriptDetailPanel {
    background: @surface;
    border: 1px solid @outline;
    border-radius: 16px;
}

QSplitter::handle {
    background: transparent;
    width: 10px;
}

QListWidget {
    background: transparent;
    border: none;
    border-radius: 10px;
    color: @onSurface;
    outline: none;
    padding: 2px;
}

QListWidget::item {
    border-radius: 9px;
    padding: 9px 10px;
    margin: 2px 0;
}

QListWidget::item:hover {
    background: @hover;
}

QListWidget::item:selected {
    background: @primaryContainer;
    color: @onPrimaryContainer;
}

QLabel#scriptCountLabel {
    color: @muted;
    font-size: 11px;
    background: @surfaceAlt;
    border-radius: 9px;
    padding: 3px 7px;
}

QFrame#scriptEmptyState {
    background: transparent;
    border: none;
}

QLabel#scriptEmptyTitleLabel {
    color: @onSurface;
    font-size: 16px;
    font-weight: 650;
}

QLabel#scriptDetailNameLabel {
    color: @onSurface;
    font-size: 24px;
    font-weight: 680;
}

QTextEdit {
    background: @surface;
    border: 1px solid @outline;
    border-radius: 14px;
    color: @onSurface;
    selection-background-color: @primary;
    selection-color: @onPrimary;
    padding: 10px;
}

QTextEdit:focus {
    border: 2px solid @focus;
}

QTableWidget {
    background: @surface;
    alternate-background-color: @surfaceHigh;
    border: 1px solid @outline;
    border-radius: 12px;
    color: @onSurface;
    gridline-color: @divider;
    selection-background-color: @primaryContainer;
    selection-color: @onPrimaryContainer;
}

QHeaderView::section {
    background: @surfaceAlt;
    color: @muted;
    border: none;
    border-bottom: 1px solid @divider;
    padding: 8px;
    font-weight: 600;
}

QTableCornerButton::section {
    background: @surfaceAlt;
    border: none;
    border-bottom: 1px solid @divider;
}

QScrollArea,
QScrollArea > QWidget > QWidget {
    background: transparent;
    border: none;
}

QScrollBar:vertical {
    background: transparent;
    width: 10px;
    margin: 3px;
}

QScrollBar::handle:vertical {
    background: @scroll;
    min-height: 28px;
    border-radius: 4px;
}

QScrollBar::add-line:vertical,
QScrollBar::sub-line:vertical,
QScrollBar::add-page:vertical,
QScrollBar::sub-page:vertical {
    background: transparent;
    height: 0;
}

QStatusBar {
    background: @rail;
    border-top: 1px solid @divider;
    color: @muted;
}

QStatusBar::item {
    border: none;
}

QToolTip {
    background: @surfaceHigh;
    color: @onSurface;
    border: 1px solid @outline;
    border-radius: 7px;
    padding: 5px 7px;
}

QDialog {
    background: @window;
    color: @onSurface;
}
    )QSS");

    const auto set = [&style](const char *token, const char *value) {
        style.replace(QLatin1String(token), QLatin1String(value));
    };
    set("@onPrimaryContainer", c.onPrimaryContainer);
    set("@onRecordContainer", c.onRecordContainer);
    set("@primaryContainer", c.primaryContainer);
    set("@recordContainer", c.recordContainer);
    set("@errorContainer", c.errorContainer);
    set("@surfaceHigh", c.surfaceHigh);
    set("@surfaceAlt", c.surfaceAlt);
    set("@recordHover", c.recordHover);
    set("@onSurface", c.onSurface);
    set("@onPrimary", c.onPrimary);
    set("@surface", c.surface);
    set("@primary", c.primary);
    set("@record", c.record);
    set("@error", c.error);
    set("@success", c.success);
    set("@selection", c.selection);
    set("@hover", c.hover);
    set("@focus", c.focus);
    set("@scroll", c.scroll);
    set("@input", c.input);
    set("@divider", c.divider);
    set("@window", c.window);
    set("@muted", c.muted);
    set("@outline", c.outline);
    set("@rail", c.rail);
    return style;
}

}

void AppTheme::apply(QApplication &application)
{
    const bool dark =
        application.styleHints()->colorScheme() == Qt::ColorScheme::Dark;
    apply(application, dark);
}

void AppTheme::apply(QApplication &application, bool dark)
{
    application.setStyleSheet(buildStyleSheet(dark));
}
