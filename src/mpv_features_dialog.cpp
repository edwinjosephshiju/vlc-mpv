#include "mpv_features_dialog.hpp"
#include "mpv_engine.hpp"
#include "app_features.hpp"

#include "qt.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QComboBox>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QDesktopServices>
#include <QUrl>
#include <QFile>
#include <QFileInfo>
#include <QFileDialog>
#include <QDir>
#include <QCoreApplication>
#include <QTreeWidget>
#include <QHeaderView>
#include <QSet>
#include <QPlainTextEdit>
#include <QFont>

static QString getCfgPsz(const char *k, const char *def = "")
{
    char *v = config_GetPsz(nullptr, k);
    QString s = v ? QString::fromUtf8(v) : QString::fromUtf8(def);
    free(v);
    return s;
}

static void setCombo(QComboBox *cb, const QString &val)
{
    int idx = cb->findData(val);
    if (idx < 0) idx = cb->findText(val, Qt::MatchFixedString);
    if (idx >= 0) cb->setCurrentIndex(idx);
    else if (cb->isEditable()) cb->setEditText(val);
}

MpvEnginePrefsPanel::MpvEnginePrefsPanel(intf_thread_t *p_intf, QWidget *parent)
    : QWidget(parent), m_intf(p_intf)
{
    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);

    MpvEngine *e = vlc_mpv::engine();
    GpuInfo gpu = e ? e->gpuInfo() : vlc_mpv::detect_gpu_info();

    auto *vsrBox = new QGroupBox("NVIDIA RTX Video Super Resolution && Video HDR", this);
    auto *vsrForm = new QFormLayout(vsrBox);
    auto *gpuLbl = new QLabel(QString("<b>%1</b> (%2 MB VRAM) &mdash; %3")
        .arg(gpu.name.isEmpty() ? "Unknown GPU" : gpu.name)
        .arg(gpu.dedicatedVramMB)
        .arg(gpu.isNvidiaRtx ? "<span style='color:#76b900;'>RTX VSR Supported</span>"
             : (gpu.isNvidia ? "NVIDIA GPU Detected" : "Standard GPU")), vsrBox);
    gpuLbl->setTextFormat(Qt::RichText);
    vsrForm->addRow("Detected Adapter:", gpuLbl);

    m_vsrAuto = new QCheckBox("Automatically enable NVIDIA RTX Video Super Resolution (d3d11vpp)", vsrBox);
    m_vsrAuto->setEnabled(gpu.isNvidia);
    vsrForm->addRow(m_vsrAuto);

    m_vsrUpscaleOnly = new QCheckBox("Only engage VSR when video resolution is below screen resolution", vsrBox);
    vsrForm->addRow(m_vsrUpscaleOnly);

    m_vsrScale = new QDoubleSpinBox(vsrBox);
    m_vsrScale->setRange(1.0, 4.0);
    m_vsrScale->setSingleStep(0.25);
    m_vsrScale->setSuffix("x");
    vsrForm->addRow("VSR Upscale Factor:", m_vsrScale);

    m_vsrMode = new QComboBox(vsrBox);
    m_vsrMode->addItem("NVIDIA RTX VSR (nvidia)", "nvidia");
    m_vsrMode->addItem("Intel VSR (intel)", "intel");
    m_vsrMode->addItem("Standard D3D11 (standard)", "standard");
    vsrForm->addRow("D3D11 VPP Scaling Mode:", m_vsrMode);

    m_trueHdr = new QCheckBox("Enable NVIDIA RTX Video HDR (requires HDR display + RTX driver)", vsrBox);
    m_trueHdr->setEnabled(gpu.isNvidiaRtx);
    vsrForm->addRow(m_trueHdr);
    lay->addWidget(vsrBox);

    auto *gpuBox = new QGroupBox("mpv Renderer && Hardware Decoding", this);
    auto *grid = new QGridLayout(gpuBox);
    m_vo = new QComboBox(gpuBox);
    m_vo->addItems({"gpu-next", "gpu", "d3d11", "direct3d"});
    m_gpuApi = new QComboBox(gpuBox);
    m_gpuApi->addItems({"d3d11", "vulkan", "opengl", "auto"});
    m_hwdec = new QComboBox(gpuBox);
    m_hwdec->addItems({"d3d11va", "nvdec", "d3d11va-copy", "nvdec-copy", "auto-safe", "auto", "no"});
    m_profile = new QComboBox(gpuBox);
    m_profile->addItems({"high-quality", "default", "fast", "gpu-hq"});
    m_scale = new QComboBox(gpuBox);
    m_scale->addItems({"spline36", "ewa_lanczos", "ewa_lanczossharp", "lanczos", "mitchell", "catmull_rom", "bilinear", "nearest"});
    m_cscale = new QComboBox(gpuBox);
    m_cscale->addItems({"spline36", "ewa_lanczos", "mitchell", "catmull_rom", "bilinear"});
    m_dscale = new QComboBox(gpuBox);
    m_dscale->addItems({"mitchell", "hermite", "spline36", "catmull_rom", "bilinear"});
    m_tscale = new QComboBox(gpuBox);
    m_tscale->addItems({"oversample", "linear", "mitchell", "sphinx", "bicubic"});
    m_toneMap = new QComboBox(gpuBox);
    m_toneMap->addItems({"auto", "bt.2446a", "spline", "bt.2390", "reinhard", "hable", "mobius", "clip"});
    m_videoSync = new QComboBox(gpuBox);
    m_videoSync->addItems({"audio", "display-resample", "display-tempo", "display-adrop", "desync"});
    m_framedrop = new QComboBox(gpuBox);
    m_framedrop->addItems({"vo", "decoder", "decoder+vo", "no"});
    m_ditherDepth = new QComboBox(gpuBox);
    m_ditherDepth->addItems({"auto", "8", "10", "no"});

    int r = 0;
    grid->addWidget(new QLabel("Video Output (vo)*:"), r, 0); grid->addWidget(m_vo, r, 1);
    grid->addWidget(new QLabel("GPU API*:"), r, 2); grid->addWidget(m_gpuApi, r++, 3);
    grid->addWidget(new QLabel("Hardware Decode:"), r, 0); grid->addWidget(m_hwdec, r, 1);
    grid->addWidget(new QLabel("Render Profile:"), r, 2); grid->addWidget(m_profile, r++, 3);
    grid->addWidget(new QLabel("Upscaler (scale):"), r, 0); grid->addWidget(m_scale, r, 1);
    grid->addWidget(new QLabel("Chroma (cscale):"), r, 2); grid->addWidget(m_cscale, r++, 3);
    grid->addWidget(new QLabel("Downscaler (dscale):"), r, 0); grid->addWidget(m_dscale, r, 1);
    grid->addWidget(new QLabel("Temporal (tscale):"), r, 2); grid->addWidget(m_tscale, r++, 3);
    grid->addWidget(new QLabel("Tone Mapping:"), r, 0); grid->addWidget(m_toneMap, r, 1);
    grid->addWidget(new QLabel("Video Sync:"), r, 2); grid->addWidget(m_videoSync, r++, 3);
    grid->addWidget(new QLabel("Framedrop:"), r, 0); grid->addWidget(m_framedrop, r, 1);
    grid->addWidget(new QLabel("Dither Depth:"), r, 2); grid->addWidget(m_ditherDepth, r++, 3);

    m_deband = new QCheckBox("Debanding Filter", gpuBox);
    m_interp = new QCheckBox("Motion Interpolation", gpuBox);
    m_hdrPeak = new QCheckBox("HDR Compute Peak", gpuBox);
    m_colorspaceHint = new QCheckBox("HDR Colorspace Hint", gpuBox);
    m_iccAuto = new QCheckBox("ICC Profile Auto", gpuBox);
    grid->addWidget(m_deband, r, 0, 1, 2);
    grid->addWidget(m_interp, r++, 2, 1, 2);
    grid->addWidget(m_hdrPeak, r, 0, 1, 2);
    grid->addWidget(m_colorspaceHint, r++, 2, 1, 2);
    grid->addWidget(m_iccAuto, r++, 0, 1, 4);

    auto *note = new QLabel("* vo / GPU API changes take full effect on next restart.", gpuBox);
    note->setEnabled(false);
    grid->addWidget(note, r, 0, 1, 4);
    lay->addWidget(gpuBox);

    auto *confBox = new QGroupBox("Custom mpv.conf && Engine Defaults", this);
    auto *cf = new QHBoxLayout(confBox);
    auto *btnEdit = new QPushButton("Edit mpv.conf...", confBox);
    auto *btnReload = new QPushButton("Reload mpv.conf", confBox);
    auto *btnReset = new QPushButton("Reset Engine Defaults", confBox);
    connect(btnEdit, &QPushButton::clicked, this, &MpvEnginePrefsPanel::openMpvConf);
    connect(btnReload, &QPushButton::clicked, this, &MpvEnginePrefsPanel::reloadMpvConf);
    connect(btnReset, &QPushButton::clicked, this, &MpvEnginePrefsPanel::resetDefaults);
    cf->addWidget(btnEdit);
    cf->addWidget(btnReload);
    cf->addStretch(1);
    cf->addWidget(btnReset);
    lay->addWidget(confBox);

    lay->addStretch(1);
    loadFromConfig();
}

void MpvEnginePrefsPanel::loadFromConfig()
{
    m_vsrAuto->setChecked(config_GetInt(nullptr, "mpv-nvidia-vsr-auto") != 0);
    m_vsrUpscaleOnly->setChecked(config_GetInt(nullptr, "mpv-nvidia-vsr-upscale-only") != 0);
    m_vsrScale->setValue(config_GetFloat(nullptr, "mpv-nvidia-vsr-scale"));
    setCombo(m_vsrMode, getCfgPsz("mpv-nvidia-vsr-mode", "nvidia"));
    m_trueHdr->setChecked(config_GetInt(nullptr, "mpv-nvidia-true-hdr") != 0);

    setCombo(m_vo, getCfgPsz("mpv-vo", "gpu-next"));
    setCombo(m_gpuApi, getCfgPsz("mpv-gpu-api", "d3d11"));
    setCombo(m_hwdec, getCfgPsz("mpv-hwdec", "auto-safe"));
    setCombo(m_profile, getCfgPsz("mpv-profile", "high-quality"));
    setCombo(m_scale, getCfgPsz("mpv-scale", "spline36"));
    setCombo(m_cscale, getCfgPsz("mpv-cscale", "spline36"));
    setCombo(m_dscale, getCfgPsz("mpv-dscale", "mitchell"));
    setCombo(m_tscale, getCfgPsz("mpv-tscale", "oversample"));
    setCombo(m_toneMap, getCfgPsz("mpv-tone-mapping", "auto"));
    setCombo(m_videoSync, getCfgPsz("mpv-video-sync", "audio"));
    setCombo(m_framedrop, getCfgPsz("mpv-framedrop", "vo"));
    setCombo(m_ditherDepth, getCfgPsz("mpv-dither-depth", "auto"));
    m_deband->setChecked(config_GetInt(nullptr, "mpv-deband") != 0);
    m_interp->setChecked(config_GetInt(nullptr, "mpv-interpolation") != 0);
    m_hdrPeak->setChecked(config_GetInt(nullptr, "mpv-hdr-compute-peak") != 0);
    m_colorspaceHint->setChecked(config_GetInt(nullptr, "mpv-target-colorspace-hint") != 0);
    m_iccAuto->setChecked(config_GetInt(nullptr, "mpv-icc-profile-auto") != 0);
}

void MpvEnginePrefsPanel::apply()
{
    config_PutInt(nullptr, "mpv-nvidia-vsr-auto", m_vsrAuto->isChecked() ? 1 : 0);
    config_PutInt(nullptr, "mpv-nvidia-vsr-upscale-only", m_vsrUpscaleOnly->isChecked() ? 1 : 0);
    config_PutFloat(nullptr, "mpv-nvidia-vsr-scale", (float)m_vsrScale->value());
    config_PutPsz(nullptr, "mpv-nvidia-vsr-mode", m_vsrMode->currentData().toString().toUtf8().constData());
    config_PutInt(nullptr, "mpv-nvidia-true-hdr", m_trueHdr->isChecked() ? 1 : 0);

    config_PutPsz(nullptr, "mpv-vo", m_vo->currentText().toUtf8().constData());
    config_PutPsz(nullptr, "mpv-gpu-api", m_gpuApi->currentText().toUtf8().constData());
    config_PutPsz(nullptr, "mpv-hwdec", m_hwdec->currentText().toUtf8().constData());
    config_PutPsz(nullptr, "mpv-profile", m_profile->currentText().toUtf8().constData());
    config_PutPsz(nullptr, "mpv-scale", m_scale->currentText().toUtf8().constData());
    config_PutPsz(nullptr, "mpv-cscale", m_cscale->currentText().toUtf8().constData());
    config_PutPsz(nullptr, "mpv-dscale", m_dscale->currentText().toUtf8().constData());
    config_PutPsz(nullptr, "mpv-tscale", m_tscale->currentText().toUtf8().constData());
    config_PutPsz(nullptr, "mpv-tone-mapping", m_toneMap->currentText().toUtf8().constData());
    config_PutPsz(nullptr, "mpv-video-sync", m_videoSync->currentText().toUtf8().constData());
    config_PutPsz(nullptr, "mpv-framedrop", m_framedrop->currentText().toUtf8().constData());
    config_PutPsz(nullptr, "mpv-dither-depth", m_ditherDepth->currentText().toUtf8().constData());
    config_PutInt(nullptr, "mpv-deband", m_deband->isChecked() ? 1 : 0);
    config_PutInt(nullptr, "mpv-interpolation", m_interp->isChecked() ? 1 : 0);
    config_PutInt(nullptr, "mpv-hdr-compute-peak", m_hdrPeak->isChecked() ? 1 : 0);
    config_PutInt(nullptr, "mpv-target-colorspace-hint", m_colorspaceHint->isChecked() ? 1 : 0);
    config_PutInt(nullptr, "mpv-icc-profile-auto", m_iccAuto->isChecked() ? 1 : 0);
}

void MpvEnginePrefsPanel::resetDefaults()
{
    m_vsrAuto->setChecked(true);
    m_vsrUpscaleOnly->setChecked(true);
    m_vsrScale->setValue(2.0);
    setCombo(m_vsrMode, "nvidia");
    m_trueHdr->setChecked(false);
    setCombo(m_vo, "gpu-next");
    setCombo(m_gpuApi, "d3d11");
    setCombo(m_hwdec, "d3d11va");
    setCombo(m_profile, "high-quality");
    setCombo(m_scale, "spline36");
    setCombo(m_cscale, "spline36");
    setCombo(m_dscale, "mitchell");
    setCombo(m_tscale, "oversample");
    setCombo(m_toneMap, "auto");
    setCombo(m_videoSync, "audio");
    setCombo(m_framedrop, "vo");
    setCombo(m_ditherDepth, "auto");
    m_deband->setChecked(false);
    m_interp->setChecked(false);
    m_hdrPeak->setChecked(true);
    m_colorspaceHint->setChecked(true);
    m_iccAuto->setChecked(false);
}

void MpvEnginePrefsPanel::openMpvConf()
{
    if (auto *e = vlc_mpv::engine()) {
        QString p = e->userMpvConfPath();
        if (!QFileInfo::exists(p)) {
            QFile f(p);
            if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
                f.write("# Custom mpv configuration for VLC-mpv\n");
                f.close();
            }
        }
        QDesktopServices::openUrl(QUrl::fromLocalFile(p));
    }
}

void MpvEnginePrefsPanel::reloadMpvConf()
{
    if (auto *e = vlc_mpv::engine()) {
        e->loadUserMpvConf();
        e->showOsdText("Reloaded mpv.conf");
    }
}

/* ==================== Live Stats Dialog ==================== */
MpvStatsDialog::MpvStatsDialog(intf_thread_t *p_intf, QWidget *parent)
    : QDialog(parent), m_intf(p_intf)
{
    setWindowTitle("mpv Live Playback Statistics");
    resize(420, 340);
    auto *lay = new QVBoxLayout(this);
    m_label = new QLabel(this);
    m_label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_label->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_label->setFont(QFont("Consolas", 10));
    lay->addWidget(m_label);
    connect(&m_timer, &QTimer::timeout, this, &MpvStatsDialog::refresh);
    m_timer.start(500);
    refresh();
}

void MpvStatsDialog::refresh()
{
    if (!isVisible()) return;
    auto *e = vlc_mpv::engine();
    if (!e) { m_label->setText("mpv engine not active."); return; }
    MpvLiveStats s = e->queryLiveStats();
    GpuInfo g = e->gpuInfo();
    m_label->setText(QString(
        "GPU:          %1\n"
        "NVIDIA VSR:   %2\n"
        "RTX True HDR: %3\n"
        "------------------------------\n"
        "Title:        %4\n"
        "Format:       %5\n"
        "Video Output: %6\n"
        "HW Decoder:   %7\n"
        "Video Codec:  %8\n"
        "Source Size:  %9 x %10 (%11)\n"
        "Output Size:  %12 x %13\n"
        "FPS:          %14\n"
        "Video Rate:   %15 kbps\n"
        "Dropped:      %16 (decoder: %17)\n"
        "------------------------------\n"
        "Audio Codec:  %18\n"
        "Audio Format: %19 ch / %20 Hz (%21)\n"
        "Audio Rate:   %22 kbps\n"
        "A/V Sync:     %23 s\n"
        "Cache Ahead:  %24 s"
    ).arg(g.name.isEmpty() ? "Unknown" : g.name)
     .arg(s.vsrActive ? "ACTIVE" : "Off")
     .arg(s.trueHdrActive ? "ACTIVE" : "Off")
     .arg(s.mediaTitle.isEmpty() ? "-" : s.mediaTitle)
     .arg(s.fileFormat.isEmpty() ? "-" : s.fileFormat)
     .arg(s.voCurrent.isEmpty() ? "-" : s.voCurrent)
     .arg(s.hwdecCurrent.isEmpty() ? "software" : s.hwdecCurrent)
     .arg(s.videoCodec.isEmpty() ? "-" : s.videoCodec)
     .arg(s.width).arg(s.height).arg(s.pixelFormat.isEmpty() ? "-" : s.pixelFormat)
     .arg(s.displayW).arg(s.displayH)
     .arg(s.fps, 0, 'f', 2)
     .arg(s.videoBitrateKbps, 0, 'f', 0)
     .arg(s.droppedFrames).arg(s.decoderDropped)
     .arg(s.audioCodec.isEmpty() ? "-" : s.audioCodec)
     .arg(s.audioChannels).arg(s.audioSampleRate).arg(s.audioFormat.isEmpty() ? "-" : s.audioFormat)
     .arg(s.audioBitrateKbps, 0, 'f', 0)
     .arg(s.avSync, 0, 'f', 4)
     .arg(s.cacheDuration, 0, 'f', 2));
}

/* ==================== mpv Command Console ==================== */
MpvConsoleDialog::MpvConsoleDialog(intf_thread_t *p_intf, QWidget *parent)
    : QDialog(parent), m_intf(p_intf)
{
    setWindowTitle("mpv Command Console");
    resize(560, 320);
    auto *lay = new QVBoxLayout(this);
    m_log = new QPlainTextEdit(this);
    m_log->setReadOnly(true);
    m_log->setFont(QFont("Consolas", 10));
    m_log->appendPlainText("Type any mpv command (e.g. 'set brightness 15', 'cycle deband', 'show-text Hello', 'seek 30'):");
    lay->addWidget(m_log, 1);

    auto *row = new QHBoxLayout();
    m_input = new QLineEdit(this);
    m_input->setPlaceholderText("mpv command...");
    auto *btnRun = new QPushButton("Run", this);
    row->addWidget(m_input, 1);
    row->addWidget(btnRun);
    lay->addLayout(row);

    connect(btnRun, &QPushButton::clicked, this, &MpvConsoleDialog::runCommand);
    connect(m_input, &QLineEdit::returnPressed, this, &MpvConsoleDialog::runCommand);
}

void MpvConsoleDialog::runCommand()
{
    QString cmd = m_input->text().trimmed();
    if (cmd.isEmpty()) return;
    m_input->clear();
    if (auto *e = vlc_mpv::engine()) {
        QString res = e->runCommandString(cmd);
        m_log->appendPlainText(QString("> %1\n  %2").arg(cmd, res));
    }
}

/* ==================== GLSL Shaders Tab (reuses Plugins & Extensions dialog) ==================== */
MpvShadersTab::MpvShadersTab(intf_thread_t *p_intf, QWidget *parent)
    : QWidget(parent), m_intf(p_intf)
{
    auto *lay = new QVBoxLayout(this);

    auto *topRow = new QHBoxLayout();
    m_status = new QLabel("Active GLSL shaders: 0", this);
    auto *btnAdd = new QPushButton("Add Shader (.glsl/.hook)...", this);
    auto *btnFolder = new QPushButton("Open Shaders Folder...", this);
    auto *btnRefresh = new QPushButton("Refresh", this);
    auto *btnClear = new QPushButton("Clear Active", this);
    auto *btnApply = new QPushButton("Apply", this);
    topRow->addWidget(m_status, 1);
    topRow->addWidget(btnAdd);
    topRow->addWidget(btnFolder);
    topRow->addWidget(btnRefresh);
    topRow->addWidget(btnClear);
    topRow->addWidget(btnApply);
    lay->addLayout(topRow);

    auto *instGroup = new QGroupBox("Installed GLSL Shaders (check to enable live in mpv)", this);
    auto *instLay = new QVBoxLayout(instGroup);
    m_installed = new QTreeWidget(instGroup);
    m_installed->setHeaderLabels({"Shader File", "Location", "Full Path"});
    m_installed->setAlternatingRowColors(true);
    m_installed->setRootIsDecorated(false);
    m_installed->setColumnWidth(0, 220);
    m_installed->setColumnWidth(1, 140);
    m_installed->header()->setStretchLastSection(true);
    instLay->addWidget(m_installed);
    lay->addWidget(instGroup, 2);

    auto *catGroup = new QGroupBox("Popular mpv GLSL Shaders (double-click to open official GitHub page)", this);
    auto *catLay = new QVBoxLayout(catGroup);
    m_catalog = new QTreeWidget(catGroup);
    m_catalog->setHeaderLabels({"Shader Pack", "Category", "Description", "Source"});
    m_catalog->setAlternatingRowColors(true);
    m_catalog->setRootIsDecorated(false);
    m_catalog->setColumnWidth(0, 140);
    m_catalog->setColumnWidth(1, 120);
    m_catalog->setColumnWidth(2, 260);
    m_catalog->header()->setStretchLastSection(true);

    struct ShaderRef { const char *name; const char *cat; const char *desc; const char *url; };
    static const ShaderRef kCatalog[] = {
        {"Anime4K", "Upscaling / Restore", "Real-time anime upscaling, line restore & highlight clamping", "https://github.com/bloc97/Anime4K"},
        {"ArtCNN", "CNN Upscaling", "Convolutional neural network luma/chroma upscalers", "https://github.com/Artoriuz/ArtCNN"},
        {"FSRCNNX", "Neural Upscaling", "High-quality 2x luma super-resolution (8-0-4-1 / 16-0-4-1)", "https://github.com/igv/FSRCNN-TensorFlow"},
        {"KrigBilateral", "Chroma Upscaling", "Edge-directed chroma upscaling guided by luma plane", "https://gist.github.com/igv/a015fc885d5c22e6891820ad89555637"},
        {"SSimSuperRes", "Luma Refinement", "Perceptually sharp luma upscaling correction", "https://gist.github.com/igv/2364ffa6e81540f29cb7ab4c9bc05b6b"},
        {"SSimDownscaler", "Downscaling", "Sharp perceptual downscaler preserving fine detail", "https://gist.github.com/igv/36508af3ffc84410fe39761d6969be10"},
        {"RAVU", "Prescalers", "Rapid and Accurate Video Upscaling shader presets", "https://github.com/bjin/mpv-prescalers"},
        {"Adaptive Sharpen", "Sharpening", "Edge-aware sharpening filter with minimal ringing", "https://gist.github.com/igv/8a77e4eb8276753b54bb94c1c50c317e"},
    };
    for (const auto &s : kCatalog) {
        auto *item = new QTreeWidgetItem(m_catalog, {s.name, s.cat, s.desc, s.url});
        item->setData(0, Qt::UserRole, QString::fromUtf8(s.url));
        item->setToolTip(3, "Double-click to open in browser");
    }
    catLay->addWidget(m_catalog);
    lay->addWidget(catGroup, 2);

    auto *searchRow = new QHBoxLayout();
    searchRow->addWidget(new QLabel("Search:", this));
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText("Filter installed shaders or catalog...");
    searchRow->addWidget(m_search, 1);
    lay->addLayout(searchRow);

    connect(btnAdd, &QPushButton::clicked, this, &MpvShadersTab::addShaderFile);
    connect(btnFolder, &QPushButton::clicked, this, &MpvShadersTab::openShadersFolder);
    connect(btnRefresh, &QPushButton::clicked, this, &MpvShadersTab::refreshList);
    connect(btnClear, &QPushButton::clicked, this, &MpvShadersTab::clearActiveShaders);
    connect(btnApply, &QPushButton::clicked, this, &MpvShadersTab::applyShaders);
    connect(m_search, &QLineEdit::textChanged, this, &MpvShadersTab::filterShaders);
    connect(m_catalog, &QTreeWidget::itemDoubleClicked, this, &MpvShadersTab::openCatalogLink);
    connect(m_installed, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *, int) {
        updateStatus();
    });

    setMinimumSize(560, 380);
    refreshList();
}

void MpvShadersTab::refreshList()
{
    m_installed->blockSignals(true);
    m_installed->clear();

    auto *e = vlc_mpv::engine();
    QStringList active = e ? e->activeGlslShaders() : QStringList();
    QSet<QString> activeNorm;
    for (const QString &p : active)
        activeNorm.insert(QDir::cleanPath(p).toLower());

    QSet<QString> seen;
    auto addFromDir = [&](const QString &dirPath, const QString &label) {
        QDir d(dirPath);
        if (!d.exists()) return;
        QStringList files = d.entryList({"*.glsl", "*.hook"}, QDir::Files | QDir::Readable, QDir::Name);
        for (const QString &fn : files) {
            QString full = QDir::toNativeSeparators(d.absoluteFilePath(fn));
            QString key = QDir::cleanPath(full).toLower();
            if (seen.contains(key)) continue;
            seen.insert(key);
            auto *it = new QTreeWidgetItem(m_installed, {fn, label, full});
            it->setFlags(it->flags() | Qt::ItemIsUserCheckable);
            it->setCheckState(0, activeNorm.contains(key) ? Qt::Checked : Qt::Unchecked);
            it->setData(0, Qt::UserRole, full);
        }
    };

    if (e) addFromDir(e->shadersDir(), "User Shaders");
    addFromDir(QDir(QCoreApplication::applicationDirPath()).filePath("shaders"), "App Shaders");

    /* Also list any custom shader paths outside the standard folders */
    for (const QString &full : active) {
        QString key = QDir::cleanPath(full).toLower();
        if (seen.contains(key)) continue;
        seen.insert(key);
        QFileInfo fi(full);
        auto *it = new QTreeWidgetItem(m_installed, {fi.fileName(), fi.exists() ? "Custom" : "Missing", full});
        it->setFlags(it->flags() | Qt::ItemIsUserCheckable);
        it->setCheckState(0, Qt::Checked);
        it->setData(0, Qt::UserRole, full);
    }

    m_installed->blockSignals(false);
    updateStatus();
    if (!m_search->text().isEmpty())
        filterShaders(m_search->text());
}

void MpvShadersTab::addShaderFile()
{
    auto *e = vlc_mpv::engine();
    QString startDir = e ? e->shadersDir() : QDir::homePath();
    QStringList files = QFileDialog::getOpenFileNames(
        this, "Add mpv GLSL Shaders", startDir, "GLSL Shaders (*.glsl *.hook);;All Files (*.*)");
    if (files.isEmpty()) return;

    QStringList current = e ? e->activeGlslShaders() : QStringList();
    QSet<QString> seen;
    for (const QString &p : current)
        seen.insert(QDir::cleanPath(p).toLower());

    for (const QString &src : files) {
        QString dst = src;
        if (e) {
            QFileInfo fi(src);
            QString target = QDir(e->shadersDir()).filePath(fi.fileName());
            if (QDir::cleanPath(src).compare(QDir::cleanPath(target), Qt::CaseInsensitive) != 0) {
                if (QFile::exists(target)) QFile::remove(target);
                if (QFile::copy(src, target)) dst = target;
            }
        }
        QString norm = QDir::cleanPath(dst).toLower();
        if (!seen.contains(norm)) {
            seen.insert(norm);
            current << QDir::toNativeSeparators(dst);
        }
    }
    if (e) {
        e->setGlslShaders(current);
        e->showOsdText(QString("GLSL Shaders: %1 active").arg(current.size()));
    }
    refreshList();
}

void MpvShadersTab::openShadersFolder()
{
    if (auto *e = vlc_mpv::engine())
        QDesktopServices::openUrl(QUrl::fromLocalFile(e->shadersDir()));
}

void MpvShadersTab::clearActiveShaders()
{
    m_installed->blockSignals(true);
    for (int i = 0; i < m_installed->topLevelItemCount(); i++)
        m_installed->topLevelItem(i)->setCheckState(0, Qt::Unchecked);
    m_installed->blockSignals(false);
    applyShaders();
}

void MpvShadersTab::applyShaders()
{
    QStringList enabled;
    for (int i = 0; i < m_installed->topLevelItemCount(); i++) {
        auto *it = m_installed->topLevelItem(i);
        if (it->checkState(0) == Qt::Checked)
            enabled << it->data(0, Qt::UserRole).toString();
    }
    if (auto *e = vlc_mpv::engine()) {
        e->setGlslShaders(enabled);
        e->showOsdText(enabled.isEmpty() ? "GLSL Shaders: Cleared"
                                         : QString("GLSL Shaders: %1 active").arg(enabled.size()));
    }
    updateStatus();
}

void MpvShadersTab::filterShaders(const QString &text)
{
    auto filterTree = [&](QTreeWidget *tw) {
        for (int i = 0; i < tw->topLevelItemCount(); i++) {
            auto *it = tw->topLevelItem(i);
            bool match = text.isEmpty();
            for (int c = 0; c < tw->columnCount() && !match; c++)
                match = it->text(c).contains(text, Qt::CaseInsensitive);
            it->setHidden(!match);
        }
    };
    filterTree(m_installed);
    filterTree(m_catalog);
}

void MpvShadersTab::openCatalogLink(QTreeWidgetItem *item, int)
{
    if (!item) return;
    QString url = item->data(0, Qt::UserRole).toString();
    if (!url.isEmpty())
        QDesktopServices::openUrl(QUrl(url));
}

void MpvShadersTab::updateStatus()
{
    int checked = 0;
    for (int i = 0; i < m_installed->topLevelItemCount(); i++) {
        if (m_installed->topLevelItem(i)->checkState(0) == Qt::Checked)
            checked++;
    }
    m_status->setText(QString("Active GLSL shaders: %1").arg(checked));
}