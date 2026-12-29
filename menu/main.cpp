#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QMainWindow>
#include <QPainter>
#include <QProcess>
#include <QPushButton>
#include <QSaveFile>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTextStream>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <map>

namespace {

struct AppSettings {
    bool vsync = false;
    bool no_limit_fps = true;
    int fps_limit = 240;
    bool show_fps = true;
    bool show_hud = true;
    bool soft_lighting = true;
    double map_zoom_default = 1.0;
    double mouse_sens = 0.14;
    double move_speed = 6.0;
    double air_control = 0.65;
    double jump_force = 8.2;
    double gravity = 22.0;
    bool flight = false;
    double fly_speed = 7.0;
    QString theme_accent = "prism";
};

bool parseBool(const QString& raw, bool defVal) {
    const QString s = raw.trimmed().toLower();
    if (s == "1" || s == "true" || s == "yes" || s == "on") return true;
    if (s == "0" || s == "false" || s == "no" || s == "off") return false;
    return defVal;
}

std::map<QString, QString> loadKvFile(const QString& path) {
    std::map<QString, QString> out;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return out;
    QTextStream in(&f);
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith('#') || line.startsWith(';')) continue;
        const int eq = line.indexOf('=');
        if (eq <= 0) continue;
        out[line.left(eq).trimmed()] = line.mid(eq + 1).trimmed();
    }
    return out;
}

AppSettings loadSettings(const QString& dirPath) {
    AppSettings s;
    std::map<QString, QString> kv = loadKvFile(QDir(dirPath).filePath("game.gcfg"));
    const auto userKv = loadKvFile(QDir(dirPath).filePath("settings.sss"));
    for (const auto& [k, v] : userKv) kv[k] = v;

    if (kv.count("vsync")) s.vsync = parseBool(kv["vsync"], s.vsync);
    if (kv.count("no_limit_fps")) s.no_limit_fps = parseBool(kv["no_limit_fps"], s.no_limit_fps);
    if (kv.count("show_fps")) s.show_fps = parseBool(kv["show_fps"], s.show_fps);
    if (kv.count("show_hud")) s.show_hud = parseBool(kv["show_hud"], s.show_hud);
    if (kv.count("soft_lighting")) s.soft_lighting = parseBool(kv["soft_lighting"], s.soft_lighting);
    if (kv.count("fps_limit")) s.fps_limit = std::clamp(kv["fps_limit"].toInt(), 1, 1500);
    if (kv.count("map_zoom_default")) s.map_zoom_default = std::clamp(kv["map_zoom_default"].toDouble(), 0.6, 3.0);
    if (kv.count("mouse_sens")) s.mouse_sens = std::clamp(kv["mouse_sens"].toDouble(), 0.02, 0.50);
    if (kv.count("move_speed")) s.move_speed = std::clamp(kv["move_speed"].toDouble(), 1.0, 30.0);
    if (kv.count("air_control")) s.air_control = std::clamp(kv["air_control"].toDouble(), 0.0, 1.0);
    if (kv.count("jump_force")) s.jump_force = std::clamp(kv["jump_force"].toDouble(), 1.0, 30.0);
    if (kv.count("gravity")) s.gravity = std::clamp(kv["gravity"].toDouble(), 1.0, 60.0);
    if (kv.count("flight")) s.flight = parseBool(kv["flight"], s.flight);
    if (kv.count("fly_speed")) s.fly_speed = std::clamp(kv["fly_speed"].toDouble(), 1.0, 40.0);
    if (kv.count("theme_accent")) s.theme_accent = kv["theme_accent"].trimmed().toLower();
    return s;
}

bool saveSettingsAtomic(const QString& path, const AppSettings& s) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
    QTextStream out(&file);
    out << "# World3D User Settings\n";
    out << "vsync=" << (s.vsync ? "true" : "false") << "\n";
    out << "no_limit_fps=" << (s.no_limit_fps ? "true" : "false") << "\n";
    out << "fps_limit=" << s.fps_limit << "\n";
    out << "show_fps=" << (s.show_fps ? "true" : "false") << "\n";
    out << "show_hud=" << (s.show_hud ? "true" : "false") << "\n";
    out << "soft_lighting=" << (s.soft_lighting ? "true" : "false") << "\n";
    out << "map_zoom_default=" << QString::number(s.map_zoom_default, 'f', 2) << "\n";
    out << "mouse_sens=" << QString::number(s.mouse_sens, 'f', 3) << "\n";
    out << "move_speed=" << QString::number(s.move_speed, 'f', 2) << "\n";
    out << "air_control=" << QString::number(s.air_control, 'f', 2) << "\n";
    out << "jump_force=" << QString::number(s.jump_force, 'f', 2) << "\n";
    out << "gravity=" << QString::number(s.gravity, 'f', 2) << "\n";
    out << "flight=" << (s.flight ? "true" : "false") << "\n";
    out << "fly_speed=" << QString::number(s.fly_speed, 'f', 2) << "\n";
    out << "theme_accent=" << s.theme_accent << "\n";
    return file.commit();
}

class GradientCanvas : public QWidget {
public:
    explicit GradientCanvas(QWidget* parent = nullptr) : QWidget(parent) {}

protected:
    void paintEvent(QPaintEvent* event) override {
        QWidget::paintEvent(event);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        QLinearGradient bg(0, 0, width(), height());
        bg.setColorAt(0.0, QColor("#090d16"));
        bg.setColorAt(0.5, QColor("#10182b"));
        bg.setColorAt(1.0, QColor("#191229"));
        p.fillRect(rect(), bg);

        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 212, 255, 26));
        p.drawEllipse(QPointF(width() * 0.14, height() * 0.18), 260, 170);

        p.setBrush(QColor(255, 110, 199, 24));
        p.drawEllipse(QPointF(width() * 0.86, height() * 0.25), 240, 180);

        p.setBrush(QColor(34, 211, 138, 20));
        p.drawEllipse(QPointF(width() * 0.65, height() * 0.90), 300, 150);
    }
};

class LauncherWindow : public QMainWindow {
public:
    LauncherWindow() {
        setWindowTitle("WORLD3D // Launcher & Studio");
        resize(940, 620);

        const QString appDir = QCoreApplication::applicationDirPath();
        settings_ = loadSettings(appDir);

        auto* canvas = new GradientCanvas(this);
        setCentralWidget(canvas);

        auto* root = new QVBoxLayout(canvas);
        root->setContentsMargins(22, 20, 22, 18);
        root->setSpacing(14);

        auto* topBar = new QHBoxLayout();
        auto* brand = new QLabel("WORLD3D <span style='color:#38bdf8;'>GL 2.1</span>");
        brand->setStyleSheet("font-size: 22px; font-weight: 800; color: #f8fafc; letter-spacing: 1px;");

        btnHome_ = new QPushButton("Main Menu");
        btnSettings_ = new QPushButton("Settings");
        btnHome_->setCheckable(true);
        btnSettings_->setCheckable(true);
        btnHome_->setChecked(true);
        btnHome_->setCursor(Qt::PointingHandCursor);
        btnSettings_->setCursor(Qt::PointingHandCursor);

        topBar->addWidget(brand);
        topBar->addStretch();
        topBar->addWidget(btnHome_);
        topBar->addWidget(btnSettings_);
        root->addLayout(topBar);

        stack_ = new QStackedWidget(this);
        stack_->addWidget(buildHomePage());
        stack_->addWidget(buildSettingsPage());
        root->addWidget(stack_, 1);

        statusBanner_ = new QLabel(this);
        statusBanner_->setStyleSheet(
            "background: rgba(15, 23, 42, 0.82);"
            "border: 1px solid rgba(56, 189, 248, 0.35);"
            "border-radius: 10px;"
            "padding: 9px 14px;"
            "color: #cbd5e1;"
            "font-size: 12px;");
        root->addWidget(statusBanner_);

        connect(btnHome_, &QPushButton::clicked, this, [this]() {
            stack_->setCurrentIndex(0);
            btnHome_->setChecked(true);
            btnSettings_->setChecked(false);
            refreshSummary();
        });
        connect(btnSettings_, &QPushButton::clicked, this, [this]() {
            stack_->setCurrentIndex(1);
            btnHome_->setChecked(false);
            btnSettings_->setChecked(true);
        });

        applyThemeStylesheet();
        syncUiFromSettings();
        refreshSummary();
    }

private:
    QWidget* makeCard(const QString& accentHex, QWidget* parent = nullptr) {
        auto* card = new QFrame(parent);
        card->setStyleSheet(QString(
            "QFrame {"
            "  background: rgba(15, 23, 42, 0.78);"
            "  border: 1px solid %1;"
            "  border-radius: 16px;"
            "}"
        ).arg(accentHex));
        return card;
    }

    QWidget* buildHomePage() {
        auto* page = new QWidget(this);
        auto* layout = new QVBoxLayout(page);
        layout->setSpacing(14);

        auto* hero = makeCard("rgba(56, 189, 248, 0.48)", page);
        auto* heroLayout = new QHBoxLayout(hero);
        heroLayout->setContentsMargins(24, 22, 24, 22);

        auto* left = new QVBoxLayout();
        auto* tag = new QLabel("RUST + OPENGL COMPATIBILITY + QT6");
        tag->setStyleSheet("color: #34d399; font-size: 11px; font-weight: 700; letter-spacing: 1.5px;");
        auto* title = new QLabel("Organic Urban Sandbox");
        title->setStyleSheet("color: #ffffff; font-size: 30px; font-weight: 800;");
        auto* desc = new QLabel(
            "Display lists, pro-alley city layout, water engine, 2D X/Z map, hotbar inventory "
            "and Shift edge-guard ready for high-FPS runs.");
        desc->setWordWrap(true);
        desc->setStyleSheet("color: #cbd5e1; font-size: 13px;");
        left->addWidget(tag);
        left->addWidget(title);
        left->addWidget(desc);

        auto* playBtn = new QPushButton("▶  LAUNCH WORLD");
        playBtn->setCursor(Qt::PointingHandCursor);
        playBtn->setMinimumSize(220, 62);
        playBtn->setStyleSheet(
            "QPushButton {"
            "  background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #10b981, stop:1 #06b6d4);"
            "  color: #041017;"
            "  border: none;"
            "  border-radius: 14px;"
            "  font-size: 15px;"
            "  font-weight: 900;"
            "  letter-spacing: 0.8px;"
            "}"
            "QPushButton:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #34d399, stop:1 #22d3ee); }"
            "QPushButton:pressed { background: #059669; }");

        heroLayout->addLayout(left, 1);
        heroLayout->addWidget(playBtn);
        layout->addWidget(hero);

        auto* presetsRow = new QHBoxLayout();
        presetsRow->setSpacing(12);

        auto* pPotato = new QPushButton("⚡ Potato / 60 FPS");
        auto* pBalanced = new QPushButton("⚖ Balanced / 240 FPS");
        auto* pUncapped = new QPushButton("🚀 Uncapped / Max FPS");
        for (auto* b : {pPotato, pBalanced, pUncapped}) {
            b->setCursor(Qt::PointingHandCursor);
            b->setMinimumHeight(44);
        }
        pPotato->setStyleSheet("background: rgba(245, 158, 11, 0.18); border: 1px solid #f59e0b; color: #fde68a; border-radius: 10px; font-weight: 700;");
        pBalanced->setStyleSheet("background: rgba(56, 189, 248, 0.18); border: 1px solid #38bdf8; color: #bae6fd; border-radius: 10px; font-weight: 700;");
        pUncapped->setStyleSheet("background: rgba(192, 132, 252, 0.18); border: 1px solid #c084fc; color: #f3e8ff; border-radius: 10px; font-weight: 700;");

        presetsRow->addWidget(pPotato);
        presetsRow->addWidget(pBalanced);
        presetsRow->addWidget(pUncapped);
        layout->addLayout(presetsRow);

        auto* statsGrid = new QGridLayout();
        statsGrid->setSpacing(12);

        auto* cPerf = makeCard("rgba(34, 211, 138, 0.42)", page);
        auto* lPerf = new QVBoxLayout(cPerf);
        lblPerfTitle_ = new QLabel("PERFORMANCE");
        lblPerfTitle_->setStyleSheet("color:#34d399; font-weight:800; font-size:11px;");
        lblPerfVal_ = new QLabel(page);
        lblPerfVal_->setStyleSheet("color:#f1f5f9; font-size:15px; font-weight:700;");
        lPerf->addWidget(lblPerfTitle_);
        lPerf->addWidget(lblPerfVal_);

        auto* cPhys = makeCard("rgba(251, 146, 60, 0.42)", page);
        auto* lPhys = new QVBoxLayout(cPhys);
        lblPhysTitle_ = new QLabel("MOVEMENT & FLIGHT");
        lblPhysTitle_->setStyleSheet("color:#fb923c; font-weight:800; font-size:11px;");
        lblPhysVal_ = new QLabel(page);
        lblPhysVal_->setStyleSheet("color:#f1f5f9; font-size:15px; font-weight:700;");
        lPhys->addWidget(lblPhysTitle_);
        lPhys->addWidget(lblPhysVal_);

        auto* cFiles = makeCard("rgba(168, 85, 247, 0.42)", page);
        auto* lFiles = new QVBoxLayout(cFiles);
        lblFilesTitle_ = new QLabel("RUNTIME FILES");
        lblFilesTitle_->setStyleSheet("color:#c084fc; font-weight:800; font-size:11px;");
        lblFilesVal_ = new QLabel(page);
        lblFilesVal_->setStyleSheet("color:#f1f5f9; font-size:13px; font-weight:600;");
        lFiles->addWidget(lblFilesTitle_);
        lFiles->addWidget(lblFilesVal_);

        statsGrid->addWidget(cPerf, 0, 0);
        statsGrid->addWidget(cPhys, 0, 1);
        statsGrid->addWidget(cFiles, 0, 2);
        layout->addLayout(statsGrid);

        connect(playBtn, &QPushButton::clicked, this, &LauncherWindow::launchWorld);
        connect(pPotato, &QPushButton::clicked, this, [this]() {
            settings_.vsync = true;
            settings_.no_limit_fps = false;
            settings_.fps_limit = 60;
            settings_.show_hud = false;
            settings_.soft_lighting = false;
            syncUiFromSettings();
            persistSettings("Potato preset applied");
        });
        connect(pBalanced, &QPushButton::clicked, this, [this]() {
            settings_.vsync = false;
            settings_.no_limit_fps = false;
            settings_.fps_limit = 240;
            settings_.show_hud = true;
            settings_.soft_lighting = true;
            syncUiFromSettings();
            persistSettings("Balanced preset applied");
        });
        connect(pUncapped, &QPushButton::clicked, this, [this]() {
            settings_.vsync = false;
            settings_.no_limit_fps = true;
            settings_.show_hud = true;
            settings_.soft_lighting = true;
            syncUiFromSettings();
            persistSettings("Uncapped preset applied");
        });

        return page;
    }

    QWidget* buildSettingsPage() {
        auto* page = new QWidget(this);
        auto* layout = new QVBoxLayout(page);
        layout->setSpacing(12);

        tabs_ = new QTabWidget(page);
        tabs_->setStyleSheet(
            "QTabWidget::pane { background: rgba(15, 23, 42, 0.78); border: 1px solid rgba(148, 163, 184, 0.25); border-radius: 14px; padding: 10px; }"
            "QTabBar::tab { background: rgba(30, 41, 59, 0.85); color: #94a3b8; padding: 10px 18px; margin-right: 6px; border-top-left-radius: 10px; border-top-right-radius: 10px; font-weight: 700; }"
            "QTabBar::tab:selected { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #0ea5e9, stop:1 #8b5cf6); color: #ffffff; }");

        auto* gTab = new QWidget(tabs_);
        auto* gGrid = new QGridLayout(gTab);
        gGrid->setSpacing(12);

        chkVsync_ = new QCheckBox("VSync (swap interval 1)");
        chkNoLimit_ = new QCheckBox("No Limit FPS (uncapped)");
        chkShowFps_ = new QCheckBox("Show FPS overlay");
        chkSoftLighting_ = new QCheckBox("Soft Lighting & Fog (key L)");

        spinFpsLimit_ = new QSpinBox();
        spinFpsLimit_->setRange(1, 1500);
        spinFpsLimit_->setSuffix(" FPS");

        comboAccent_ = new QComboBox();
        comboAccent_->addItem("Prism Cyan / Violet", "prism");
        comboAccent_->addItem("Emerald Grid", "emerald");
        comboAccent_->addItem("Amber Sunset", "amber");

        gGrid->addWidget(chkVsync_, 0, 0);
        gGrid->addWidget(chkNoLimit_, 0, 1);
        gGrid->addWidget(chkShowFps_, 1, 0);
        gGrid->addWidget(chkSoftLighting_, 1, 1);
        gGrid->addWidget(new QLabel("FPS Limit:"), 2, 0);
        gGrid->addWidget(spinFpsLimit_, 2, 1);
        gGrid->addWidget(new QLabel("Launcher Accent:"), 3, 0);
        gGrid->addWidget(comboAccent_, 3, 1);
        tabs_->addTab(gTab, "🎨 Graphics");

        auto* mTab = new QWidget(tabs_);
        auto* mGrid = new QGridLayout(mTab);
        mGrid->setSpacing(12);

        chkFlight_ = new QCheckBox("Allow Flight (double Space)");
        spinSens_ = new QDoubleSpinBox(); spinSens_->setRange(0.02, 0.50); spinSens_->setSingleStep(0.02); spinSens_->setDecimals(3);
        spinMove_ = new QDoubleSpinBox(); spinMove_->setRange(1.0, 30.0); spinMove_->setSingleStep(0.5);
        spinAir_ = new QDoubleSpinBox(); spinAir_->setRange(0.0, 1.0); spinAir_->setSingleStep(0.05);
        spinJump_ = new QDoubleSpinBox(); spinJump_->setRange(1.0, 30.0); spinJump_->setSingleStep(0.2);
        spinGrav_ = new QDoubleSpinBox(); spinGrav_->setRange(1.0, 60.0); spinGrav_->setSingleStep(1.0);
        spinFly_ = new QDoubleSpinBox(); spinFly_->setRange(1.0, 40.0); spinFly_->setSingleStep(0.5);

        mGrid->addWidget(chkFlight_, 0, 0, 1, 2);
        mGrid->addWidget(new QLabel("Mouse Sensitivity"), 1, 0); mGrid->addWidget(spinSens_, 1, 1);
        mGrid->addWidget(new QLabel("Move Speed"), 2, 0); mGrid->addWidget(spinMove_, 2, 1);
        mGrid->addWidget(new QLabel("Air Control"), 3, 0); mGrid->addWidget(spinAir_, 3, 1);
        mGrid->addWidget(new QLabel("Jump Force"), 1, 2); mGrid->addWidget(spinJump_, 1, 3);
        mGrid->addWidget(new QLabel("Gravity"), 2, 2); mGrid->addWidget(spinGrav_, 2, 3);
        mGrid->addWidget(new QLabel("Fly Speed"), 3, 2); mGrid->addWidget(spinFly_, 3, 3);
        tabs_->addTab(mTab, "🏃 Movement");

        auto* hTab = new QWidget(tabs_);
        auto* hGrid = new QGridLayout(hTab);
        hGrid->setSpacing(12);

        chkShowHud_ = new QCheckBox("Show HUD (crosshair, hotbar, minimap)");
        spinMapZoom_ = new QDoubleSpinBox();
        spinMapZoom_->setRange(0.6, 3.0);
        spinMapZoom_->setSingleStep(0.1);

        hGrid->addWidget(chkShowHud_, 0, 0, 1, 2);
        hGrid->addWidget(new QLabel("Default 2D Map Zoom"), 1, 0);
        hGrid->addWidget(spinMapZoom_, 1, 1);
        tabs_->addTab(hTab, "🗺 HUD & Map");

        layout->addWidget(tabs_, 1);

        auto* actions = new QHBoxLayout();
        auto* btnSave = new QPushButton("💾 Save settings.sss");
        auto* btnSavePlay = new QPushButton("▶ Save & Launch");
        auto* btnReset = new QPushButton("↺ Reset Defaults");

        btnSave->setStyleSheet("background:#0284c7; color:white; padding:10px 18px; border-radius:10px; font-weight:700;");
        btnSavePlay->setStyleSheet("background:#10b981; color:#041017; padding:10px 18px; border-radius:10px; font-weight:800;");
        btnReset->setStyleSheet("background:rgba(239,68,68,0.2); border:1px solid #ef4444; color:#fecaca; padding:10px 18px; border-radius:10px; font-weight:700;");

        actions->addWidget(btnReset);
        actions->addStretch();
        actions->addWidget(btnSave);
        actions->addWidget(btnSavePlay);
        layout->addLayout(actions);

        connect(btnSave, &QPushButton::clicked, this, [this]() {
            collectSettingsFromUi();
            applyThemeStylesheet();
            persistSettings("Saved settings.sss");
        });
        connect(btnSavePlay, &QPushButton::clicked, this, [this]() {
            collectSettingsFromUi();
            applyThemeStylesheet();
            if (persistSettings("Saved settings.sss")) launchWorld();
        });
        connect(btnReset, &QPushButton::clicked, this, [this]() {
            settings_ = AppSettings{};
            syncUiFromSettings();
            applyThemeStylesheet();
            persistSettings("Reset to defaults");
        });

        return page;
    }

    void syncUiFromSettings() {
        chkVsync_->setChecked(settings_.vsync);
        chkNoLimit_->setChecked(settings_.no_limit_fps);
        chkShowFps_->setChecked(settings_.show_fps);
        chkSoftLighting_->setChecked(settings_.soft_lighting);
        chkShowHud_->setChecked(settings_.show_hud);
        chkFlight_->setChecked(settings_.flight);

        spinFpsLimit_->setValue(settings_.fps_limit);
        spinMapZoom_->setValue(settings_.map_zoom_default);
        spinSens_->setValue(settings_.mouse_sens);
        spinMove_->setValue(settings_.move_speed);
        spinAir_->setValue(settings_.air_control);
        spinJump_->setValue(settings_.jump_force);
        spinGrav_->setValue(settings_.gravity);
        spinFly_->setValue(settings_.fly_speed);

        const int idx = comboAccent_->findData(settings_.theme_accent);
        comboAccent_->setCurrentIndex(idx >= 0 ? idx : 0);
    }

    void collectSettingsFromUi() {
        settings_.vsync = chkVsync_->isChecked();
        settings_.no_limit_fps = chkNoLimit_->isChecked();
        settings_.show_fps = chkShowFps_->isChecked();
        settings_.soft_lighting = chkSoftLighting_->isChecked();
        settings_.show_hud = chkShowHud_->isChecked();
        settings_.flight = chkFlight_->isChecked();

        settings_.fps_limit = spinFpsLimit_->value();
        settings_.map_zoom_default = spinMapZoom_->value();
        settings_.mouse_sens = spinSens_->value();
        settings_.move_speed = spinMove_->value();
        settings_.air_control = spinAir_->value();
        settings_.jump_force = spinJump_->value();
        settings_.gravity = spinGrav_->value();
        settings_.fly_speed = spinFly_->value();
        settings_.theme_accent = comboAccent_->currentData().toString();
    }

    void applyThemeStylesheet() {
        QString accent = "#38bdf8";
        if (settings_.theme_accent == "emerald") accent = "#10b981";
        else if (settings_.theme_accent == "amber") accent = "#f59e0b";

        const QString navStyle = QString(
            "QPushButton { background: rgba(30, 41, 59, 0.8); color: #cbd5e1; border: 1px solid rgba(148,163,184,0.3); border-radius: 10px; padding: 8px 16px; font-weight: 700; }"
            "QPushButton:checked { background: %1; color: #051018; border-color: %1; }"
        ).arg(accent);
        btnHome_->setStyleSheet(navStyle);
        btnSettings_->setStyleSheet(navStyle);
    }

    bool persistSettings(const QString& msg) {
        const QString path = QDir(QCoreApplication::applicationDirPath()).filePath("settings.sss");
        const bool ok = saveSettingsAtomic(path, settings_);
        refreshSummary();
        statusBanner_->setText(ok ? ("✔ " + msg + " → " + path) : ("✖ Failed to write " + path));
        return ok;
    }

    void refreshSummary() {
        const QString capText = settings_.no_limit_fps
            ? "Uncapped"
            : QString("%1 FPS").arg(settings_.fps_limit);
        lblPerfVal_->setText(QString("%1 · Light %2 · HUD %3")
                                .arg(capText)
                                .arg(settings_.soft_lighting ? "ON" : "OFF")
                                .arg(settings_.show_hud ? "ON" : "OFF"));

        lblPhysVal_->setText(QString("Jump %1 · Grav %2 · Flight %3")
                                .arg(settings_.jump_force, 0, 'f', 1)
                                .arg(settings_.gravity, 0, 'f', 1)
                                .arg(settings_.flight ? "ON" : "OFF"));

        const QString dir = QCoreApplication::applicationDirPath();
        const bool hasWorld = QFile::exists(QDir(dir).filePath("world3d"));
        const bool hasAssets = QDir(QDir(dir).filePath("assets")).exists();
        lblFilesVal_->setText(QString("world3d: %1  |  assets: %2")
                                 .arg(hasWorld ? "OK" : "MISSING")
                                 .arg(hasAssets ? "OK" : "MISSING"));
    }

    void launchWorld() {
        const QString dir = QCoreApplication::applicationDirPath();
        const QString bin = QDir(dir).filePath("world3d");
        if (!QFile::exists(bin)) {
            statusBanner_->setText("✖ world3d not found next to launcher.");
            return;
        }
        QProcess proc;
        proc.setWorkingDirectory(dir);
        if (proc.startDetached(bin, {})) {
            statusBanner_->setText("▶ Launched world3d");
        } else {
            statusBanner_->setText("✖ Failed to launch world3d");
        }
    }

    AppSettings settings_;
    QStackedWidget* stack_ = nullptr;
    QTabWidget* tabs_ = nullptr;
    QPushButton* btnHome_ = nullptr;
    QPushButton* btnSettings_ = nullptr;
    QLabel* statusBanner_ = nullptr;

    QLabel* lblPerfTitle_ = nullptr; QLabel* lblPerfVal_ = nullptr;
    QLabel* lblPhysTitle_ = nullptr; QLabel* lblPhysVal_ = nullptr;
    QLabel* lblFilesTitle_ = nullptr; QLabel* lblFilesVal_ = nullptr;

    QCheckBox* chkVsync_ = nullptr;
    QCheckBox* chkNoLimit_ = nullptr;
    QCheckBox* chkShowFps_ = nullptr;
    QCheckBox* chkSoftLighting_ = nullptr;
    QCheckBox* chkShowHud_ = nullptr;
    QCheckBox* chkFlight_ = nullptr;

    QSpinBox* spinFpsLimit_ = nullptr;
    QComboBox* comboAccent_ = nullptr;
    QDoubleSpinBox* spinMapZoom_ = nullptr;
    QDoubleSpinBox* spinSens_ = nullptr;
    QDoubleSpinBox* spinMove_ = nullptr;
    QDoubleSpinBox* spinAir_ = nullptr;
    QDoubleSpinBox* spinJump_ = nullptr;
    QDoubleSpinBox* spinGrav_ = nullptr;
    QDoubleSpinBox* spinFly_ = nullptr;
};

} // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    LauncherWindow win;
    win.show();
    return app.exec();
}