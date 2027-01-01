#ifndef VLC_MPV_APP_FEATURES_HPP_
#define VLC_MPV_APP_FEATURES_HPP_

#include <QObject>
#include <QPoint>
#include <QString>
#include <QTimer>

class MainInterface;
struct intf_thread_t;

namespace vlc_mpv {

void apply_theme(const QString &mode, const QString &accentHex = QString());
void toggle_dark_mode(intf_thread_t *p_intf);
bool is_dark_theme_active();
bool detect_windows_dark_mode();

void install_app_features(MainInterface *mi, intf_thread_t *p_intf);
void show_mpv_settings_dialog(MainInterface *mi, intf_thread_t *p_intf);
void show_mpv_stats_dialog(MainInterface *mi, intf_thread_t *p_intf);
void show_mpv_console_dialog(MainInterface *mi, intf_thread_t *p_intf);
void apply_theme_from_config();

} // namespace vlc_mpv

class VlcMpvEventFilter : public QObject
{
    Q_OBJECT
public:
    VlcMpvEventFilter(MainInterface *mi, intf_thread_t *p_intf, QObject *parent = nullptr);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void pollFullscreenMouse();

private:
    bool handleKeyPress(class QKeyEvent *ke);
    void setVideoFullscreen(bool fs);
    void toggleVideoFullscreen();
    bool isTextInputFocused() const;
    bool isVideoAreaWidget(QObject *obj) const;

    MainInterface *m_mi = nullptr;
    intf_thread_t *m_intf = nullptr;
    bool m_videoFs = false;
    QTimer m_fsMouseTimer;
    QPoint m_lastCursorPos;
};

#endif
