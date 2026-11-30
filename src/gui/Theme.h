#pragma once
#include <QString>

// Единая тёмная тема Slac Launcher
inline QString appStyleSheet() {
    return QStringLiteral(R"QSS(
* { font-family: "Segoe UI"; font-size: 10pt; color: #ebeff8; }
QMainWindow, QDialog { background: #12141c; }
QMessageBox, QInputDialog, QFileDialog { background: #12141c; }
QLabel { background: transparent; }
QLabel[role="muted"] { color: #97a2b7; }
QLabel[role="small"] { color: #7d879c; font-size: 9pt; }
QLabel[role="title"] { font-size: 21pt; font-weight: 700; }
QLabel[role="h2"] { font-size: 13pt; font-weight: 600; }
QLabel[role="logo"] { font-size: 22pt; font-weight: 800; color: #5b6eff; letter-spacing: 4px; }
QLabel[role="chip"] { background: #232838; border-radius: 11px; padding: 4px 12px; color: #aab4cb; }
QLabel[role="code"] { font-size: 30pt; font-weight: 800; letter-spacing: 6px; color: #ffffff;
                      background: #171a24; border: 1px solid #2c3246; border-radius: 12px; padding: 14px 22px; }
QLabel[role="percent"] { font-size: 32pt; font-weight: 800; color: #ffffff; }
QLabel[role="step"] { color: #aab4cb; }
QLabel[role="error"] { color: #ff6b70; }
QLabel[role="placeholder"] { background: #232838; color: #aab4cb; border-radius: 10px; padding: 12px 22px;
                             font-size: 12pt; font-weight: 600; }
QFrame#sep { background: #2c3246; border: none; }
QWidget#card { background: #1b1f2b; border: 1px solid #2c3246; border-radius: 16px; }
QWidget#panel { background: #171a24; border: 1px solid #2c3246; border-radius: 10px; }

QPushButton { background: #232838; border: 1px solid #2c3246; border-radius: 9px; padding: 8px 16px; }
QPushButton:hover { background: #2b3146; border-color: #3a4260; }
QPushButton:pressed { background: #1f2434; }
QPushButton:disabled { color: #626b82; background: #1b1f2b; border-color: #232838; }
QPushButton[variant="primary"] { background: #5b6eff; border: none; color: #ffffff; font-weight: 600; }
QPushButton[variant="primary"]:hover { background: #7383ff; }
QPushButton[variant="primary"]:pressed { background: #4a5ce6; }
QPushButton[variant="primary"]:disabled { background: #2e3563; color: #8b93c9; }
QPushButton[variant="danger"] { color: #ff6b70; }
QPushButton[variant="danger"]:hover { background: #3a1f27; border-color: #6e2c35; }
QPushButton[variant="tab"] { background: #171a24; color: #97a2b7; font-weight: 600; }
QPushButton[variant="tab"]:hover { background: #20253a; color: #ebeff8; }
QPushButton[variant="tab"]:checked { background: #2a3270; border-color: #5b6eff; color: #ffffff; }
QPushButton[variant="ghost"] { background: transparent; border: none; }
QPushButton[variant="ghost"]:hover { background: #232838; }
QPushButton[variant="account"] { background: #1b1f2b; border: 1px solid #2c3246; border-radius: 22px; padding: 6px 18px 6px 8px; }
QPushButton[variant="account"]:hover { background: #232838; border-color: #3a4260; }

QLineEdit, QSpinBox, QComboBox, QPlainTextEdit {
    background: #171a24; border: 1px solid #2c3246; border-radius: 9px; padding: 7px 10px;
    selection-background-color: #5b6eff; }
QLineEdit:focus, QSpinBox:focus, QComboBox:focus, QPlainTextEdit:focus { border-color: #5b6eff; }
QLineEdit:disabled, QSpinBox:disabled, QComboBox:disabled { color: #626b82; }
QSpinBox::up-button, QSpinBox::down-button { width: 0; border: none; }
QComboBox::drop-down { border: none; width: 26px; }
QComboBox QAbstractItemView { background: #1b1f2b; border: 1px solid #2c3246; outline: 0;
                              selection-background-color: #5b6eff; padding: 4px; }

QListWidget, QTreeWidget { background: #171a24; border: 1px solid #2c3246; border-radius: 10px;
                           outline: 0; padding: 4px; }
QListWidget::item { border-radius: 10px; margin: 1px 0; }
QListWidget::item:hover { background: #20253a; }
QListWidget::item:selected { background: #2a3270; }
QListWidget::indicator { width: 16px; height: 16px; border-radius: 5px; border: 1px solid #3a4260;
                         background: #12141c; margin-left: 8px; }
QListWidget::indicator:hover { border-color: #5b6eff; }
QListWidget::indicator:checked { background: #5b6eff; border-color: #5b6eff; }
QListWidget#nav { padding: 6px; }
QListWidget#nav::item { padding-left: 12px; font-weight: 600; color: #aab4cb; }
QListWidget#nav::item:selected { background: #5b6eff; color: #ffffff; }
QPlainTextEdit#console { background: #0b0d13; border-radius: 10px; padding: 8px;
                         font-family: "Consolas"; font-size: 9pt; }
QTextBrowser { background: transparent; border: none; selection-background-color: #5b6eff; }
QSplitter::handle { background: transparent; }
QTreeWidget::item { padding: 5px 4px; border-radius: 6px; }
QTreeWidget::item:hover { background: #20253a; }
QTreeWidget::item:selected { background: #5b6eff; color: #ffffff; }
QHeaderView::section { background: transparent; color: #97a2b7; border: none;
                       border-bottom: 1px solid #2c3246; padding: 6px 8px; font-weight: 600; }

QRadioButton, QCheckBox { spacing: 9px; padding: 3px 0; }
QRadioButton:disabled, QCheckBox:disabled { color: #626b82; }
QCheckBox::indicator { width: 16px; height: 16px; border-radius: 5px; border: 1px solid #3a4260; background: #171a24; }
QCheckBox::indicator:checked { background: #5b6eff; border-color: #5b6eff; }
QRadioButton::indicator { width: 16px; height: 16px; border-radius: 9px; border: 1px solid #3a4260; background: #171a24; }
QRadioButton::indicator:checked { border-color: #5b6eff;
    background: qradialgradient(cx:0.5, cy:0.5, radius:0.5, fx:0.5, fy:0.5,
                                stop:0 #5b6eff, stop:0.45 #5b6eff, stop:0.55 #171a24, stop:1 #171a24); }
QRadioButton::indicator:disabled { border-color: #2c3246; background: #171a24; }

QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: #353c58; border-radius: 4px; min-height: 30px; }
QScrollBar::handle:vertical:hover { background: #48507a; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
QScrollBar::handle:horizontal { background: #353c58; border-radius: 4px; min-width: 30px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: none; }

QProgressBar { background: #171a24; border: none; border-radius: 4px; max-height: 8px; min-height: 8px; color: transparent; }
QProgressBar::chunk { background: #5b6eff; border-radius: 4px; }
QToolTip { background: #232838; color: #ebeff8; border: 1px solid #3a4260; padding: 5px 8px; }
)QSS");
}
