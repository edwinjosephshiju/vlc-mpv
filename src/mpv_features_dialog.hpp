#ifndef VLC_MPV_FEATURES_DIALOG_HPP_
#define VLC_MPV_FEATURES_DIALOG_HPP_

#include <QDialog>
#include <QWidget>
#include <QTimer>

struct intf_thread_t;
class QComboBox;
class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QPlainTextEdit;
class QLineEdit;

class MpvEnginePrefsPanel : public QWidget
{
    Q_OBJECT
public:
    explicit MpvEnginePrefsPanel(intf_thread_t *p_intf, QWidget *parent = nullptr);
    void apply();

private slots:
    void resetDefaults();
    void openMpvConf();
    void reloadMpvConf();

private:
    void loadFromConfig();

    intf_thread_t *m_intf = nullptr;

    /* GPU / NVIDIA VSR */
    QCheckBox *m_vsrAuto = nullptr;
    QCheckBox *m_vsrUpscaleOnly = nullptr;
    QDoubleSpinBox *m_vsrScale = nullptr;
    QComboBox *m_vsrMode = nullptr;
    QCheckBox *m_trueHdr = nullptr;

    /* Renderer & Scaling */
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

class MpvShadersTab : public QWidget
{
    Q_OBJECT
public:
    explicit MpvShadersTab(intf_thread_t *p_intf, QWidget *parent = nullptr);

private slots:
    void refreshList();
    void addShaderFile();
    void openShadersFolder();
    void clearActiveShaders();
    void applyShaders();
    void filterShaders(const QString &text);
    void openCatalogLink(class QTreeWidgetItem *item, int col);

private:
    void updateStatus();

    intf_thread_t *m_intf = nullptr;
    QLabel *m_status = nullptr;
    class QTreeWidget *m_installed = nullptr;
    class QTreeWidget *m_catalog = nullptr;
    QLineEdit *m_search = nullptr;
};

#endif