#include "mpv_features_dialog.hpp"
#include "mpv_engine.hpp"
#include "app_features.hpp"

#include "qt.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGridLayout>
#include <QTabWidget>
#include <QGroupBox>
#include <QComboBox>
#include <QCheckBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QSlider>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QHeaderView>
#include <QFileDialog>
#include <QDesktopServices>
#include <QUrl>
#include <QFile>
#include <QFileInfo>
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

MpvSettingsDialog::MpvSettingsDialog(intf_thread_t *p_intf, QWidget *parent)
    : QDialog(parent), m_intf(p_intf)
{
    setWindowTitle("mpv Engine Settings & NVIDIA RTX Controls");
    resize(720, 560);

    auto *root = new QVBoxLayout(this);
    auto *tabs = new QTabWidget(this);
    tabs->addTab(buildGpuVsrTab(), "NVIDIA RTX / GPU");
    tabs->addTab(buildVideoTab(), "Video & Color");
    tabs->addTab(buildAudioTab(), "Audio");
    tabs->addTab(buildSubtitlesTab(), "Subtitles");
    tabs->addTab(buildPlaybackTab(), "Playback & Network");
    tabs->addTab(buildInterfaceTab(), "Interface & Theme");
    tabs->addTab(buildShortcutsTab(), "Keyboard Shortcuts");
    root->addWidget(tabs, 1);

    auto *btns = new QHBoxLayout();
    auto *btnReset = new QPushButton("Reset Defaults", this);
    auto *btnApply = new QPushButton("Apply", this);
    auto *btnSave = new QPushButton("Save & Close", this);
    auto *btnCancel = new QPushButton("Cancel", this);
    btnSave->setDefault(true);
    btns->addWidget(btnReset);
    btns->addStretch(1);
    btns->addWidget(btnApply);
    btns->addWidget(btnSave);
    btns->addWidget(btnCancel);
    root->addLayout(btns);

    connect(btnReset, &QPushButton::clicked, this, &MpvSettingsDialog::resetDefaults);
    connect(btnApply, &QPushButton::clicked, this, &MpvSettingsDialog::applySettings);
    connect(btnSave, &QPushButton::clicked, this, &MpvSettingsDialog::saveAndClose);
    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);

    loadFromConfig();
}

QWidget *MpvSettingsDialog::buildGpuVsrTab()
{
    auto *page = new QWidget(this);
    auto *lay = new QVBoxLayout(page);

    MpvEngine *e = vlc_mpv::engine();
    GpuInfo gpu = e ? e->gpuInfo() : vlc_mpv::detect_gpu_info();

    auto *vsrBox = new QGroupBox("NVIDIA RTX Video Super Resolution & Video HDR", page);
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

    auto *gpuBox = new QGroupBox("mpv Renderer & Hardware Decoding", page);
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

    m_deband = new QCheckBox("Debanding", gpuBox);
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
    note->setStyleSheet("color:#888888; font-size:11px;");
    grid->addWidget(note, r, 0, 1, 4);
    lay->addWidget(gpuBox);
    lay->addStretch(1);
    return page;
}

QWidget *MpvSettingsDialog::buildVideoTab()
{
    auto *page = new QWidget(this);
    auto *lay = new QVBoxLayout(page);

    auto *colorBox = new QGroupBox("Live Color Adjustments (mpv)", page);
    auto *cf = new QFormLayout(colorBox);
    auto makeSlider = [colorBox](const char *prop) {
        auto *s = new QSlider(Qt::Horizontal, colorBox);
        s->setRange(-100, 100);
        s->setValue(0);
        QObject::connect(s, &QSlider::valueChanged, [prop](int v) {
            if (auto *e = vlc_mpv::engine()) e->setPropertyDouble(prop, (double)v);
        });
        return s;
    };
    m_brightness = makeSlider("brightness");
    m_contrast = makeSlider("contrast");
    m_saturation = makeSlider("saturation");
    m_hue = makeSlider("hue");
    m_gamma = makeSlider("gamma");
    cf->addRow("Brightness:", m_brightness);
    cf->addRow("Contrast:", m_contrast);
    cf->addRow("Saturation:", m_saturation);
    cf->addRow("Hue:", m_hue);
    cf->addRow("Gamma:", m_gamma);

    auto *resetColorBtn = new QPushButton("Reset Color Sliders", colorBox);
    connect(resetColorBtn, &QPushButton::clicked, [this]() {
        m_brightness->setValue(0); m_contrast->setValue(0); m_saturation->setValue(0);
        m_hue->setValue(0); m_gamma->setValue(0);
    });
    cf->addRow("", resetColorBtn);
    lay->addWidget(colorBox);

    auto *geomBox = new QGroupBox("Geometry, Filters & Screenshots", page);
    auto *gf = new QFormLayout(geomBox);
    m_sharpen = new QDoubleSpinBox(geomBox); m_sharpen->setRange(-2.0, 5.0); m_sharpen->setSingleStep(0.1);
    m_panscan = new QDoubleSpinBox(geomBox); m_panscan->setRange(0.0, 1.0); m_panscan->setSingleStep(0.05);
    m_rotate = new QComboBox(geomBox); m_rotate->addItems({"0", "90", "180", "270"});
    m_flipH = new QCheckBox("Flip Horizontal (hflip)", geomBox);
    m_flipV = new QCheckBox("Flip Vertical (vflip)", geomBox);
    m_aspect = new QComboBox(geomBox); m_aspect->addItems({"", "16:9", "4:3", "1:1", "16:10", "2.35:1", "2.39:1", "21:9"});
    m_crop = new QComboBox(geomBox); m_crop->addItems({"", "16:9", "4:3", "1:1", "16:10", "2.35:1"});
    m_deint = new QComboBox(geomBox);
    m_deint->addItem("Off", "no"); m_deint->addItem("Auto", "auto"); m_deint->addItem("On", "yes");
    m_shotFmt = new QComboBox(geomBox); m_shotFmt->addItems({"png", "jpg", "webp", "jxl"});
    m_shotDir = new QLineEdit(geomBox);
    auto *browseShot = new QPushButton("Browse...", geomBox);
    connect(browseShot, &QPushButton::clicked, this, &MpvSettingsDialog::browseScreenshotDir);
    auto *shotRow = new QHBoxLayout(); shotRow->addWidget(m_shotDir, 1); shotRow->addWidget(browseShot);
    m_shotTpl = new QLineEdit(geomBox);
    m_customVf = new QLineEdit(geomBox);
    m_customVf->setPlaceholderText("e.g. eq=contrast=1.1,hqdn3d");

    gf->addRow("Sharpen:", m_sharpen);
    gf->addRow("Pan-Scan:", m_panscan);
    gf->addRow("Rotation (°):", m_rotate);
    auto *flips = new QHBoxLayout(); flips->addWidget(m_flipH); flips->addWidget(m_flipV);
    gf->addRow("Flip:", flips);
    gf->addRow("Aspect Override:", m_aspect);
    gf->addRow("Crop:", m_crop);
    gf->addRow("Deinterlace:", m_deint);
    gf->addRow("Screenshot Format:", m_shotFmt);
    gf->addRow("Screenshot Folder:", shotRow);
    gf->addRow("Filename Template:", m_shotTpl);
    gf->addRow("Custom vf Chain:", m_customVf);
    lay->addWidget(geomBox);
    lay->addStretch(1);
    return page;
}

QWidget *MpvSettingsDialog::buildAudioTab()
{
    auto *page = new QWidget(this);
    auto *lay = new QVBoxLayout(page);
    auto *box = new QGroupBox("Audio Engine & Filters (mpv)", page);
    auto *f = new QFormLayout(box);

    m_audioDev = new QComboBox(box);
    if (auto *e = vlc_mpv::engine()) {
        for (const auto &d : e->listAudioDevices())
            m_audioDev->addItem(d.second, d.first);
    }
    m_audioCh = new QComboBox(box);
    m_audioCh->addItems({"auto", "auto-safe", "stereo", "mono", "5.1", "7.1"});
    m_volMax = new QSpinBox(box); m_volMax->setRange(100, 300); m_volMax->setSuffix("%");
    m_volSave = new QCheckBox("Remember volume across restarts", box);
    m_pitchCorr = new QCheckBox("Pitch correction when changing playback speed", box);
    m_audioExcl = new QCheckBox("Exclusive audio mode (WASAPI)", box);
    m_loudnorm = new QCheckBox("Enable loudness normalization (FFmpeg loudnorm)", box);
    m_customAf = new QLineEdit(box);
    m_customAf->setPlaceholderText("e.g. dynaudnorm,acompressor");

    f->addRow("Audio Output Device:", m_audioDev);
    f->addRow("Channels:", m_audioCh);
    f->addRow("Maximum Volume:", m_volMax);
    f->addRow(m_volSave);
    f->addRow(m_pitchCorr);
    f->addRow(m_audioExcl);
    f->addRow(m_loudnorm);
    f->addRow("Custom af Chain:", m_customAf);
    lay->addWidget(box);
    lay->addStretch(1);
    return page;
}

QWidget *MpvSettingsDialog::buildSubtitlesTab()
{
    auto *page = new QWidget(this);
    auto *lay = new QVBoxLayout(page);
    auto *box = new QGroupBox("Subtitle Rendering (libass / mpv)", page);
    auto *f = new QFormLayout(box);

    m_subVis = new QCheckBox("Show subtitles by default", box);
    m_subScale = new QDoubleSpinBox(box); m_subScale->setRange(0.2, 4.0); m_subScale->setSingleStep(0.1);
    m_subPos = new QSpinBox(box); m_subPos->setRange(0, 150);
    m_subAuto = new QComboBox(box); m_subAuto->addItems({"fuzzy", "exact", "all", "no"});
    m_subAssOverride = new QComboBox(box); m_subAssOverride->addItems({"no", "scale", "force", "strip"});
    m_subFont = new QLineEdit(box);
    m_subBold = new QCheckBox("Bold subtitle text", box);
    m_subBorder = new QDoubleSpinBox(box); m_subBorder->setRange(0.0, 10.0); m_subBorder->setSingleStep(0.5);
    m_subShadow = new QDoubleSpinBox(box); m_subShadow->setRange(0.0, 10.0); m_subShadow->setSingleStep(0.5);

    f->addRow(m_subVis);
    f->addRow("Subtitle Scale:", m_subScale);
    f->addRow("Vertical Position (0-150):", m_subPos);
    f->addRow("Auto-Load Mode:", m_subAuto);
    f->addRow("ASS Style Override:", m_subAssOverride);
    f->addRow("Font Family:", m_subFont);
    f->addRow(m_subBold);
    f->addRow("Outline Thickness:", m_subBorder);
    f->addRow("Shadow Offset:", m_subShadow);
    lay->addWidget(box);
    lay->addStretch(1);
    return page;
}

QWidget *MpvSettingsDialog::buildPlaybackTab()
{
    auto *page = new QWidget(this);
    auto *lay = new QVBoxLayout(page);

    auto *pbBox = new QGroupBox("Continue Watching & Playback", page);
    auto *f = new QFormLayout(pbBox);
    m_continueMode = new QComboBox(pbBox);
    m_continueMode->addItem("Ask (Show VLC Resume Prompt)", 1);
    m_continueMode->addItem("Always Continue Automatically", 2);
    m_continueMode->addItem("Never", 0);
    m_resumeTimeout = new QSpinBox(pbBox); m_resumeTimeout->setRange(3, 60); m_resumeTimeout->setSuffix(" s");
    m_keepOpen = new QCheckBox("Keep player open after playback ends", pbBox);
    m_osdLevel = new QSpinBox(pbBox); m_osdLevel->setRange(0, 3);
    f->addRow("Continue Playback:", m_continueMode);
    f->addRow("Resume Banner Timeout:", m_resumeTimeout);
    f->addRow(m_keepOpen);
    f->addRow("OSD Level (0-3):", m_osdLevel);
    lay->addWidget(pbBox);

    auto *netBox = new QGroupBox("Cache & Streaming (yt-dlp)", page);
    auto *nf = new QFormLayout(netBox);
    m_cacheMb = new QSpinBox(netBox); m_cacheMb->setRange(10, 4096); m_cacheMb->setSuffix(" MiB");
    m_cacheSecs = new QSpinBox(netBox); m_cacheSecs->setRange(0, 3600); m_cacheSecs->setSuffix(" s");
    m_ytdlFmt = new QComboBox(netBox);
    m_ytdlFmt->setEditable(true);
    m_ytdlFmt->addItems({
        "bestvideo[height<=?1080]+bestaudio/best",
        "bestvideo[height<=?2160]+bestaudio/best",
        "bestvideo[height<=?1440]+bestaudio/best",
        "bestvideo[height<=?720]+bestaudio/best",
        "bestvideo[height<=?480]+bestaudio/best",
        "bestaudio/best",
        "best"
    });
    nf->addRow("Demuxer Max Cache:", m_cacheMb);
    nf->addRow("Read-Ahead Seconds:", m_cacheSecs);
    nf->addRow("yt-dlp Format:", m_ytdlFmt);
    lay->addWidget(netBox);

    auto *confBox = new QGroupBox("Custom mpv.conf", page);
    auto *cf = new QHBoxLayout(confBox);
    auto *btnEdit = new QPushButton("Edit mpv.conf", confBox);
    auto *btnReload = new QPushButton("Reload mpv.conf", confBox);
    connect(btnEdit, &QPushButton::clicked, this, &MpvSettingsDialog::openMpvConf);
    connect(btnReload, &QPushButton::clicked, this, &MpvSettingsDialog::reloadMpvConf);
    cf->addWidget(btnEdit);
    cf->addWidget(btnReload);
    cf->addStretch(1);
    lay->addWidget(confBox);
    lay->addStretch(1);
    return page;
}

QWidget *MpvSettingsDialog::buildInterfaceTab()
{
    auto *page = new QWidget(this);
    auto *lay = new QVBoxLayout(page);
    auto *box = new QGroupBox("Appearance, Dark Interface & Window", page);
    auto *f = new QFormLayout(box);

    m_theme = new QComboBox(box);
    m_theme->addItem("Follow Windows System Theme", "system");
    m_theme->addItem("Dark Mode (Original VLC 3.x Dark Palette)", "dark");
    m_theme->addItem("Light Mode (Classic VLC)", "light");

    m_accent = new QComboBox(box);
    m_accent->addItem("VLC Orange (#FF8800)", "#ff8800");
    m_accent->addItem("NVIDIA Green (#76B900)", "#76b900");
    m_accent->addItem("Sky Blue (#2A82DA)", "#2a82da");
    m_accent->addItem("Teal (#00A3A3)", "#00a3a3");
    m_accent->addItem("Purple (#8A5CF6)", "#8a5cf6");

    m_fsCtrl = new QCheckBox("Show floating controller in fullscreen mode", box);
    m_pauseMin = new QCheckBox("Pause playback when minimized", box);
    m_autoresize = new QCheckBox("Resize window to native video dimensions", box);

    f->addRow("Interface Theme:", m_theme);
    f->addRow("Accent Color:", m_accent);
    f->addRow(m_fsCtrl);
    f->addRow(m_pauseMin);
    f->addRow(m_autoresize);
    lay->addWidget(box);
    lay->addStretch(1);
    return page;
}

QWidget *MpvSettingsDialog::buildShortcutsTab()
{
    auto *page = new QWidget(this);
    auto *lay = new QVBoxLayout(page);
    auto *tbl = new QTableWidget(page);
    tbl->setColumnCount(2);
    tbl->setHorizontalHeaderLabels({"Shortcut", "Action"});
    tbl->horizontalHeader()->setStretchLastSection(true);
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setAlternatingRowColors(true);

    static const char *rows[][2] = {
        {"F / Double-Click", "Toggle Video Fullscreen (VLC floating controller)"},
        {"Esc", "Exit Fullscreen"},
        {"F11", "Toggle Interface Fullscreen"},
        {"Space", "Play / Pause"},
        {"Ctrl+Up / Up", "Volume +5% (with mpv OSD bar)"},
        {"Ctrl+Down / Down", "Volume -5% (with mpv OSD bar)"},
        {"Mouse Wheel", "Volume ±5% (Shift: Seek ±5s, Ctrl: Sub scale)"},
        {"M", "Mute / Unmute"},
        {"Left / Right", "Seek -5s / +5s (with mpv OSD bar)"},
        {"Shift + Left / Right", "Extra-short jump -3s / +3s"},
        {"Alt + Left / Right", "Short jump -10s / +10s"},
        {"Ctrl + Left / Right", "Medium jump -60s / +60s"},
        {"Ctrl+Alt + Left / Right", "Long jump -300s / +300s"},
        {"+ / - / =", "Speed Faster / Slower / Normal (1.0x)"},
        {"] / [", "Fine Speed +0.1x / -0.1x"},
        {"N / P", "Next / Previous Playlist Item"},
        {"Shift+N / Shift+P", "Next / Previous Chapter"},
        {"S / Shift+S", "Stop / Take Snapshot"},
        {"E", "Frame Step Forward"},
        {"T", "Show Time / Position OSD"},
        {"L / R", "Cycle Loop Mode / Toggle Random"},
        {"B / Shift+A", "Cycle Audio Track / Cycle Audio Device"},
        {"V / Shift+V / Alt+V", "Cycle Sub / Toggle Sub / Reverse Sub"},
        {"J / K", "Audio Delay -50ms / +50ms"},
        {"G / H", "Subtitle Delay -50ms / +50ms"},
        {"Ctrl+0", "Reset Subtitle Scale to 100%"},
        {"A / C / O", "Cycle Aspect Ratio / Crop / Toggle Autoscale"},
        {"D / Shift+D", "Cycle Deinterlace / Mode"},
        {"Z / Shift+Z", "Cycle Zoom / Reset Zoom"},
        {"Alt+1 / 2 / 3 / 4", "Zoom 1:4 / 1:2 / 1:1 / 2:1"},
        {"Alt+R/C/D/F (+Shift)", "Crop / Uncrop Top/Bottom/Left/Right"},
        {"Ctrl+L / Ctrl+H / Ctrl+W", "Playlist / Minimal View / Clear Playlist"},
        {"Ctrl+E / Ctrl+P", "Effects & Filters / VLC Preferences"},
        {"Ctrl+O / Ctrl+N / Ctrl+T", "Open File / Open URL / Jump to Time"},
        {"Ctrl+I / Ctrl+J / Ctrl+M", "Media Info / Codec Info / Messages"},
        {"Ctrl+Alt+V", "Toggle NVIDIA RTX Video Super Resolution"},
        {"Ctrl+D", "Toggle VLC Dark Mode"},
        {"I / Shift+I / Ctrl+Shift+I", "Toggle FSC (FS) / mpv OSD Stats / Stats Window"},
        {"` or ~", "Open mpv Command Console"},
        {"Ctrl+Alt+P / Ctrl+Q", "mpv Engine Settings / Quit"},
    };
    tbl->setRowCount((int)ARRAY_SIZE(rows));
    for (int i = 0; i < (int)ARRAY_SIZE(rows); i++) {
        tbl->setItem(i, 0, new QTableWidgetItem(rows[i][0]));
        tbl->setItem(i, 1, new QTableWidgetItem(rows[i][1]));
    }
    tbl->resizeColumnToContents(0);
    lay->addWidget(tbl);
    return page;
}

void MpvSettingsDialog::loadFromConfig()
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

    if (auto *e = vlc_mpv::engine()) {
        m_brightness->setValue((int)e->getPropertyDouble("brightness"));
        m_contrast->setValue((int)e->getPropertyDouble("contrast"));
        m_saturation->setValue((int)e->getPropertyDouble("saturation"));
        m_hue->setValue((int)e->getPropertyDouble("hue"));
        m_gamma->setValue((int)e->getPropertyDouble("gamma"));
    }
    m_sharpen->setValue(config_GetFloat(nullptr, "mpv-sharpen"));
    m_panscan->setValue(config_GetFloat(nullptr, "mpv-panscan"));
    setCombo(m_rotate, QString::number((int)config_GetInt(nullptr, "mpv-rotate")));
    m_flipH->setChecked(config_GetInt(nullptr, "mpv-flip-h") != 0);
    m_flipV->setChecked(config_GetInt(nullptr, "mpv-flip-v") != 0);
    setCombo(m_aspect, getCfgPsz("aspect-ratio"));
    setCombo(m_crop, getCfgPsz("crop"));
    setCombo(m_deint, getCfgPsz("deinterlace-mode", "auto"));
    setCombo(m_shotFmt, getCfgPsz("mpv-screenshot-format", "png"));
    m_shotDir->setText(getCfgPsz("mpv-screenshot-dir"));
    m_shotTpl->setText(getCfgPsz("mpv-screenshot-template", "vlc-mpv-%F-%P"));
    m_customVf->setText(getCfgPsz("mpv-custom-vf"));

    setCombo(m_audioCh, getCfgPsz("mpv-audio-channels", "auto"));
    m_volMax->setValue((int)config_GetInt(nullptr, "qt-max-volume"));
    m_volSave->setChecked(config_GetInt(nullptr, "volume-save") != 0);
    m_pitchCorr->setChecked(config_GetInt(nullptr, "mpv-audio-pitch-correction") != 0);
    m_audioExcl->setChecked(config_GetInt(nullptr, "mpv-audio-exclusive") != 0);
    m_loudnorm->setChecked(config_GetInt(nullptr, "mpv-loudnorm") != 0);
    m_customAf->setText(getCfgPsz("mpv-custom-af"));

    m_subVis->setChecked(config_GetInt(nullptr, "mpv-sub-visibility") != 0);
    m_subScale->setValue(config_GetFloat(nullptr, "mpv-sub-scale"));
    m_subPos->setValue((int)config_GetInt(nullptr, "mpv-sub-pos"));
    setCombo(m_subAuto, getCfgPsz("mpv-sub-auto", "fuzzy"));
    setCombo(m_subAssOverride, getCfgPsz("mpv-sub-ass-override", "no"));
    m_subFont->setText(getCfgPsz("mpv-sub-font", "Segoe UI"));
    m_subBold->setChecked(config_GetInt(nullptr, "mpv-sub-bold") != 0);
    m_subBorder->setValue(config_GetFloat(nullptr, "mpv-sub-border-size"));
    m_subShadow->setValue(config_GetFloat(nullptr, "mpv-sub-shadow-offset"));

    int cont = (int)config_GetInt(nullptr, "qt-continue");
    int cidx = m_continueMode->findData(cont);
    if (cidx >= 0) m_continueMode->setCurrentIndex(cidx);
    m_resumeTimeout->setValue((int)config_GetInt(nullptr, "vlc-mpv-resume-timeout"));
    m_keepOpen->setChecked(config_GetInt(nullptr, "mpv-keep-open") != 0);
    m_osdLevel->setValue((int)config_GetInt(nullptr, "mpv-osd-level"));
    m_cacheMb->setValue((int)config_GetInt(nullptr, "mpv-cache-mb"));
    m_cacheSecs->setValue((int)config_GetInt(nullptr, "mpv-cache-secs"));
    m_ytdlFmt->setEditText(getCfgPsz("mpv-ytdl-format", "bestvideo[height<=?1080]+bestaudio/best"));

    setCombo(m_theme, getCfgPsz("vlc-mpv-theme", "system"));
    setCombo(m_accent, getCfgPsz("vlc-mpv-accent", "#ff8800"));
    m_fsCtrl->setChecked(config_GetInt(nullptr, "qt-fs-controller") != 0);
    m_pauseMin->setChecked(config_GetInt(nullptr, "qt-pause-minimized") != 0);
    m_autoresize->setChecked(config_GetInt(nullptr, "qt-video-autoresize") != 0);
}

void MpvSettingsDialog::applySettings()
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

    config_PutFloat(nullptr, "mpv-sharpen", (float)m_sharpen->value());
    config_PutFloat(nullptr, "mpv-panscan", (float)m_panscan->value());
    config_PutInt(nullptr, "mpv-rotate", m_rotate->currentText().toInt());
    config_PutInt(nullptr, "mpv-flip-h", m_flipH->isChecked() ? 1 : 0);
    config_PutInt(nullptr, "mpv-flip-v", m_flipV->isChecked() ? 1 : 0);
    config_PutPsz(nullptr, "aspect-ratio", m_aspect->currentText().toUtf8().constData());
    config_PutPsz(nullptr, "crop", m_crop->currentText().toUtf8().constData());
    config_PutPsz(nullptr, "deinterlace-mode", m_deint->currentData().toString().toUtf8().constData());
    config_PutPsz(nullptr, "mpv-screenshot-format", m_shotFmt->currentText().toUtf8().constData());
    config_PutPsz(nullptr, "mpv-screenshot-dir", m_shotDir->text().toUtf8().constData());
    config_PutPsz(nullptr, "mpv-screenshot-template", m_shotTpl->text().toUtf8().constData());
    config_PutPsz(nullptr, "mpv-custom-vf", m_customVf->text().toUtf8().constData());

    config_PutPsz(nullptr, "mpv-audio-channels", m_audioCh->currentText().toUtf8().constData());
    config_PutInt(nullptr, "qt-max-volume", m_volMax->value());
    config_PutInt(nullptr, "volume-save", m_volSave->isChecked() ? 1 : 0);
    config_PutInt(nullptr, "mpv-audio-pitch-correction", m_pitchCorr->isChecked() ? 1 : 0);
    config_PutInt(nullptr, "mpv-audio-exclusive", m_audioExcl->isChecked() ? 1 : 0);
    config_PutInt(nullptr, "mpv-loudnorm", m_loudnorm->isChecked() ? 1 : 0);
    config_PutPsz(nullptr, "mpv-custom-af", m_customAf->text().toUtf8().constData());

    config_PutInt(nullptr, "mpv-sub-visibility", m_subVis->isChecked() ? 1 : 0);
    config_PutFloat(nullptr, "mpv-sub-scale", (float)m_subScale->value());
    config_PutInt(nullptr, "mpv-sub-pos", m_subPos->value());
    config_PutPsz(nullptr, "mpv-sub-auto", m_subAuto->currentText().toUtf8().constData());
    config_PutPsz(nullptr, "mpv-sub-ass-override", m_subAssOverride->currentText().toUtf8().constData());
    config_PutPsz(nullptr, "mpv-sub-font", m_subFont->text().toUtf8().constData());
    config_PutInt(nullptr, "mpv-sub-bold", m_subBold->isChecked() ? 1 : 0);
    config_PutFloat(nullptr, "mpv-sub-border-size", (float)m_subBorder->value());
    config_PutFloat(nullptr, "mpv-sub-shadow-offset", (float)m_subShadow->value());

    config_PutInt(nullptr, "qt-continue", m_continueMode->currentData().toInt());
    config_PutInt(nullptr, "vlc-mpv-resume-timeout", m_resumeTimeout->value());
    config_PutInt(nullptr, "mpv-keep-open", m_keepOpen->isChecked() ? 1 : 0);
    config_PutInt(nullptr, "mpv-osd-level", m_osdLevel->value());
    config_PutInt(nullptr, "mpv-cache-mb", m_cacheMb->value());
    config_PutInt(nullptr, "mpv-cache-secs", m_cacheSecs->value());
    config_PutPsz(nullptr, "mpv-ytdl-format", m_ytdlFmt->currentText().toUtf8().constData());

    QString theme = m_theme->currentData().toString();
    QString accent = m_accent->currentData().toString();
    config_PutPsz(nullptr, "vlc-mpv-theme", theme.toUtf8().constData());
    config_PutPsz(nullptr, "vlc-mpv-accent", accent.toUtf8().constData());
    config_PutInt(nullptr, "qt-dark-palette", theme == "dark" ? 1 : 0);
    config_PutInt(nullptr, "qt-fs-controller", m_fsCtrl->isChecked() ? 1 : 0);
    config_PutInt(nullptr, "qt-pause-minimized", m_pauseMin->isChecked() ? 1 : 0);
    config_PutInt(nullptr, "qt-video-autoresize", m_autoresize->isChecked() ? 1 : 0);
    config_SaveConfigFile(nullptr);

    if (auto *e = vlc_mpv::engine()) {
        e->applyAllSettings();
        e->setAspectRatio(m_aspect->currentText().toUtf8().constData());
        e->setCrop(m_crop->currentText().toUtf8().constData());
        e->setPropertyString("deinterlace", m_deint->currentData().toString().toUtf8().constData());
        if (m_audioDev->currentData().isValid())
            e->setAudioDevice(m_audioDev->currentData().toString().toUtf8().constData());
        e->setPropertyString("hwdec", m_hwdec->currentText().toUtf8().constData());
        e->showOsdText("mpv settings applied");
    }
    vlc_mpv::apply_theme(theme, accent);
}

void MpvSettingsDialog::saveAndClose() { applySettings(); accept(); }
void MpvSettingsDialog::resetDefaults()
{
    m_vsrAuto->setChecked(true); m_vsrUpscaleOnly->setChecked(true); m_vsrScale->setValue(2.0);
    setCombo(m_vsrMode, "nvidia"); m_trueHdr->setChecked(false);
    setCombo(m_vo, "gpu-next"); setCombo(m_gpuApi, "d3d11"); setCombo(m_hwdec, "d3d11va");
    setCombo(m_profile, "high-quality"); setCombo(m_scale, "spline36"); setCombo(m_cscale, "spline36");
    setCombo(m_dscale, "mitchell"); setCombo(m_tscale, "oversample");
    m_deband->setChecked(false); m_interp->setChecked(false);
    m_brightness->setValue(0); m_contrast->setValue(0); m_saturation->setValue(0);
    m_hue->setValue(0); m_gamma->setValue(0);
}
void MpvSettingsDialog::browseScreenshotDir()
{
    QString d = QFileDialog::getExistingDirectory(this, "Choose Screenshot Directory", m_shotDir->text());
    if (!d.isEmpty()) m_shotDir->setText(d);
}
void MpvSettingsDialog::openMpvConf()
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
void MpvSettingsDialog::reloadMpvConf()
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
