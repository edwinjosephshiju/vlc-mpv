#ifndef VLC_MPV_FEATURES_DIALOG_HPP_
#define VLC_MPV_FEATURES_DIALOG_HPP_

#include <QDialog>
#include <QTimer>

struct intf_thread_t;
class QComboBox;
class QCheckBox;
class QSpinBox;
class QDoubleSpinBox;
class QLineEdit;
class QSlider;
class QLabel;
class QPlainTextEdit;

class MpvSettingsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit MpvSettingsDialog(intf_thread_t *p_intf, QWidget *parent = nullptr);

private slots:
    void applySettings();
    void saveAndClose();
    void resetDefaults();
    void browseScreenshotDir();
    void openMpvConf();
    void reloadMpvConf();

private:
    void loadFromConfig();
    QWidget *buildGpuVsrTab();
    QWidget *buildVideoTab();
    QWidget *buildAudioTab();
    QWidget *buildSubtitlesTab();
    QWidget *buildPlaybackTab();
    QWidget *buildInterfaceTab();
    QWidget *buildShortcutsTab();

    intf_thread_t *m_intf = nullptr;

    /* GPU / NVIDIA VSR */
    QCheckBox *m_vsrAuto = nullptr;
    QCheckBox *m_vsrUpscaleOnly = nullptr;
    QDoubleSpinBox *m_vsrScale = nullptr;
    QComboBox *m_vsrMode = nullptr;
    QCheckBox *m_trueHdr = nullptr;
    QComboBox *m_vo = nullptr;
    QComboBox *m_gpuApi = nullptr;
    QComboBox *m_hwdec = nullptr;
    QComboBox *m_profile = nullptr;
    QComboBox *m_scale = nullptr;
    QComboBox *m_cscale = nullptr;
    QComboBox *m_dscale = nullptr;
    QComboBox *m_tscale = nullptr;
    QComboBox *m_toneMap = nullptr;
    QComboBox *m_videoSync = nullptr;
    QComboBox *m_framedrop = nullptr;
    QComboBox *m_ditherDepth = nullptr;
    QCheckBox *m_deband = nullptr;
    QCheckBox *m_interp = nullptr;
    QCheckBox *m_hdrPeak = nullptr;
    QCheckBox *m_colorspaceHint = nullptr;
    QCheckBox *m_iccAuto = nullptr;

    /* Video & Color */
    QSlider *m_brightness = nullptr;
    QSlider *m_contrast = nullptr;
    QSlider *m_saturation = nullptr;
    QSlider *m_hue = nullptr;
    QSlider *m_gamma = nullptr;
    QDoubleSpinBox *m_sharpen = nullptr;
    QDoubleSpinBox *m_panscan = nullptr;
    QComboBox *m_rotate = nullptr;
    QCheckBox *m_flipH = nullptr;
    QCheckBox *m_flipV = nullptr;
    QComboBox *m_aspect = nullptr;
    QComboBox *m_crop = nullptr;
    QComboBox *m_deint = nullptr;
    QComboBox *m_shotFmt = nullptr;
    QLineEdit *m_shotDir = nullptr;
    QLineEdit *m_shotTpl = nullptr;
    QLineEdit *m_customVf = nullptr;

    /* Audio */
    QComboBox *m_audioDev = nullptr;
    QComboBox *m_audioCh = nullptr;
    QSpinBox *m_volMax = nullptr;
    QCheckBox *m_volSave = nullptr;
    QCheckBox *m_pitchCorr = nullptr;
    QCheckBox *m_audioExcl = nullptr;
    QCheckBox *m_loudnorm = nullptr;
    QLineEdit *m_customAf = nullptr;

    /* Subtitles */
    QCheckBox *m_subVis = nullptr;
    QDoubleSpinBox *m_subScale = nullptr;
    QSpinBox *m_subPos = nullptr;
    QComboBox *m_subAuto = nullptr;
    QComboBox *m_subAssOverride = nullptr;
    QLineEdit *m_subFont = nullptr;
    QCheckBox *m_subBold = nullptr;
    QDoubleSpinBox *m_subBorder = nullptr;
    QDoubleSpinBox *m_subShadow = nullptr;

    /* Playback & Network */
    QComboBox *m_continueMode = nullptr;
    QSpinBox *m_resumeTimeout = nullptr;
    QCheckBox *m_keepOpen = nullptr;
    QSpinBox *m_osdLevel = nullptr;
    QSpinBox *m_cacheMb = nullptr;
    QSpinBox *m_cacheSecs = nullptr;
    QComboBox *m_ytdlFmt = nullptr;

    /* Interface & Theme */
    QComboBox *m_theme = nullptr;
    QComboBox *m_accent = nullptr;
    QCheckBox *m_fsCtrl = nullptr;
    QCheckBox *m_pauseMin = nullptr;
    QCheckBox *m_autoresize = nullptr;
};

class MpvStatsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit MpvStatsDialog(intf_thread_t *p_intf, QWidget *parent = nullptr);

private slots:
    void refresh();

private:
    intf_thread_t *m_intf = nullptr;
    QTimer m_timer;
    QLabel *m_label = nullptr;
};

class MpvConsoleDialog : public QDialog
{
    Q_OBJECT
public:
    explicit MpvConsoleDialog(intf_thread_t *p_intf, QWidget *parent = nullptr);

private slots:
    void runCommand();

private:
    intf_thread_t *m_intf = nullptr;
    QPlainTextEdit *m_log = nullptr;
    QLineEdit *m_input = nullptr;
};

#endif
