#ifndef VLC_MPV_ENGINE_HPP_
#define VLC_MPV_ENGINE_HPP_

#include <vlc_common.h>
#include <vlc_input.h>
#include <vlc_playlist.h>
#include <vlc_interface.h>

#include <mpv/client.h>

#include <QString>
#include <QStringList>
#include <QMutex>
#include <QThread>
#include <QMap>
#include <QVector>
#include <QPair>

#include <atomic>

class MpvEngine;

struct GpuInfo {
    QString name;
    unsigned int vendorId = 0;
    unsigned int deviceId = 0;
    quint64 dedicatedVramMB = 0;
    bool isNvidia = false;
    bool isNvidiaRtx = false;
    bool isIntel = false;
    bool isAmd = false;
};

struct MpvLiveStats {
    QString videoCodec;
    QString audioCodec;
    QString hwdecCurrent;
    QString voCurrent;
    QString mediaTitle;
    QString fileFormat;
    QString pixelFormat;
    QString colorspace;
    QString audioFormat;
    int width = 0;
    int height = 0;
    int displayW = 0;
    int displayH = 0;
    double fps = 0.0;
    double videoBitrateKbps = 0.0;
    double audioBitrateKbps = 0.0;
    double avSync = 0.0;
    double cacheDuration = 0.0;
    int64_t droppedFrames = 0;
    int64_t decoderDropped = 0;
    int64_t audioChannels = 0;
    int64_t audioSampleRate = 0;
    bool vsrActive = false;
    bool trueHdrActive = false;
};

namespace vlc_mpv {

void core_init(QObject *app);
void core_shutdown();

void set_main_intf(intf_thread_t *intf);
intf_thread_t *get_main_intf();

MpvEngine *engine();
void set_engine(MpvEngine *e);

GpuInfo detect_gpu_info();

bool intercept_var_set(vlc_object_t *obj, const char *name, int type, const vlc_value_t &val);
bool intercept_var_get(vlc_object_t *obj, const char *name, int type, vlc_value_t *val);

void register_object(vlc_object_t *obj);
void unregister_object(vlc_object_t *obj);

void var_set_internal_int(vlc_object_t *obj, const char *name, int64_t val);
void var_set_internal_bool(vlc_object_t *obj, const char *name, bool val);
void var_set_internal_float(vlc_object_t *obj, const char *name, float val);
void var_set_internal_str(vlc_object_t *obj, const char *name, const char *val);
void var_set_internal_addr(vlc_object_t *obj, const char *name, void *val);
void var_clear_choices_internal(vlc_object_t *obj, const char *name);
void var_add_choice_int_internal(vlc_object_t *obj, const char *name, int64_t val, const char *text);
void var_add_choice_str_internal(vlc_object_t *obj, const char *name, const char *val, const char *text);

} // namespace vlc_mpv

class MpvEngine
{
public:
    explicit MpvEngine(intf_thread_t *intf, playlist_t *pl);
    ~MpvEngine();

    bool init();
    void stopPlaybackForQuit();
    void shutdown();
    bool didShutdownTimeout() const { return m_shutdownTimedOut.load(); }

    void attachVideoWindow(void *hwnd);
    void detachVideoWindow();

    mpv_handle *handle() const { return m_mpv; }
    const GpuInfo &gpuInfo() const { return m_gpu; }

    /* Apply persisted mpv/GPU/VSR/audio/sub/network settings */
    void applyAllSettings();
    void applyVideoFilters();
    void applyAudioFilters();
    void loadUserMpvConf();
    QString userMpvConfPath() const;

    /* Raw mpv command / property access */
    QString runCommandString(const QString &cmd);
    void showOsdText(const QString &text, int durationMs = 1800);
    void toggleStatsOverlay();
    MpvLiveStats queryLiveStats() const;
    QString getPropertyString(const char *name) const;
    double getPropertyDouble(const char *name, double def = 0.0) const;
    int64_t getPropertyInt(const char *name, int64_t def = 0) const;
    bool getPropertyBool(const char *name, bool def = false) const;

    /* GLSL Shaders */
    QString shadersDir() const;
    QStringList activeGlslShaders() const;
    void setGlslShaders(const QStringList &paths);
    void applyGlslShaders();

    /* Playback control */
    void loadFile(const char *uri, bool append = false, bool playNow = true);
    void play();
    void pause();
    void togglePause();
    void setPaused(bool p);
    void stop();
    void next();
    void prev();
    void seekPercent(double pos01);
    void seekTimeUs(int64_t us);
    void seekRelativeSec(double sec);
    void frameStep();
    void frameBackStep();

    /* A-B loop */
    void cycleABLoop();
    void clearABLoop();

    /* Track / option cycling (for keyboard shortcuts) */
    void cycleAudioTrack();
    void cycleAudioDevice();
    void cycleVideoTrack();
    void cycleSubtitleTrack();
    void reverseSubtitleTrack();
    void toggleSubtitleVisibility();
    void cycleAspectRatio();
    void cycleCrop();
    void cycleZoom();
    void toggleAutoscale();
    void cycleDeinterlace();
    void cycleDeinterlaceMode();
    void cycleLoopMode();
    void adjustPixelCrop(int top, int bottom, int left, int right);
    void setPixelCrop(int top, int bottom, int left, int right);
    void showProgressOsd();
    void nextChapter();
    void prevChapter();

    /* Rate / Volume / Mute */
    void setSpeed(double rate);
    double getSpeed() const;
    void setVolume(float vol01);
    float getVolume() const;
    void setMute(bool mute);
    bool getMute() const;

    /* Tracks */
    void setAudioTrack(int64_t id);
    void setVideoTrack(int64_t id);
    void setSubtitleTrack(int64_t id);
    void addSubtitleFile(const char *path);

    /* Video / Audio adjustments */
    void setAspectRatio(const char *ar);
    void setCrop(const char *crop);
    void setZoom(double z);
    void setDeinterlace(int enable, const char *mode);
    void setRotation(int degrees);
    void setFlipH(bool flip);
    void setFlipV(bool flip);
    void setNvidiaVsr(bool enabled, double scale = 2.0, const QString &mode = "nvidia", bool trueHdr = false);
    bool isNvidiaVsrActive() const { return m_vsrActive.load(); }
    bool isTrueHdrActive() const { return m_trueHdrActive.load(); }
    void setPropertyString(const char *name, const char *val);
    void setPropertyDouble(const char *name, double val);
    void setPropertyBool(const char *name, bool val);
    void setPropertyInt(const char *name, int64_t val);
    void setEqualizer(bool enabled, double preamp, const QString &bandsStr);
    void setLoudnorm(bool enabled);
    void setLoopMode(int mode);
    void setRandom(bool enabled);
    void setAudioDelayUs(int64_t us);
    void setSubDelayUs(int64_t us);
    void adjustAudioDelayMs(int deltaMs);
    void adjustSubDelayMs(int deltaMs);
    void adjustSubScale(double delta);
    void adjustSubPos(int delta);
    void setSubFscOffset(bool fscVisible, int fscHeightPx, int screenHeightPx);
    void setAudioDevice(const char *dev);
    QVector<QPair<QString, QString>> listAudioDevices() const;
    void takeSnapshot();
    void setOntop(bool ontop);

    /* Continue watching persistence */
    void saveCurrentResumeTime(bool force = false);
    void checkAndPromptResume();
    QString lastSavedResumeUri() const { return m_lastResumeUri; }
    int64_t lastSavedResumeTimeUs() const { return m_lastResumeTimeUs; }

    /* State */
    input_thread_t *currentInput();
    input_item_t *currentItem();
    vout_thread_t *currentVout() const { return m_vout; }
    audio_output_t *currentAout() const { return m_aout; }
    playlist_status_t status() const;
    int64_t timeUs() const { return m_timeUs.load(); }
    int64_t lengthUs() const { return m_lengthUs.load(); }
    double position01() const { return m_position.load(); }
    int state() const { return m_state.load(); }
    void setCurrentItem(input_item_t *item);
    void ensureInputCreated();
    void updateStats();
    void refreshTracks();
    void refreshChapters();
    void refreshMetadata();
    void refreshAudioDevices();
    void populateChoices();

    void handleEvent(const mpv_event *ev);

    /* Playlist item lookup */
    playlist_item_t *findItemById(int id);
    playlist_item_t *findItemByInput(const input_item_t *item);
    playlist_item_t *addItemNode(input_item_t *item, playlist_item_t *parent, int pos);
    void removeItemNode(playlist_item_t *item);
    int nextItemId() { return m_nextItemId++; }
    void syncCurrentIndexFromItem(playlist_item_t *item);

    mutable QMutex m_mutex{QMutex::Recursive};

private:
    void eventLoop();
    void postIMEvent(int eventType, input_item_t *item = nullptr);
    void postPLEvent(int eventType, int itemId, int parentId = 0);
    void syncInputStateVars();
    void updateAutoVsrForVideoSize(int w, int h);

    intf_thread_t *m_intf = nullptr;
    playlist_t *m_playlist = nullptr;
    mpv_handle *m_mpv = nullptr;
    input_thread_t *m_input = nullptr;
    input_item_t *m_currentItem = nullptr;
    vout_thread_t *m_vout = nullptr;
    audio_output_t *m_aout = nullptr;
    vout_window_t *m_voutWindow = nullptr;

    GpuInfo m_gpu;
    QThread *m_eventThread = nullptr;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_shuttingDown{false};
    std::atomic<bool> m_shutdownTimedOut{false};
    std::atomic<bool> m_resumeSavePending{false};
    std::atomic<bool> m_videoAttached{false};

    std::atomic<int> m_state{END_S};
    std::atomic<int64_t> m_timeUs{0};
    std::atomic<int64_t> m_lengthUs{0};
    std::atomic<double> m_position{0.0};
    std::atomic<double> m_speed{1.0};
    std::atomic<float> m_volume{1.0f};
    std::atomic<bool> m_mute{false};
    std::atomic<bool> m_eof{false};
    std::atomic<int> m_loopMode{0};
    std::atomic<bool> m_random{false};
    std::atomic<bool> m_hasVideo{false};
    std::atomic<bool> m_vsrActive{false};
    std::atomic<bool> m_trueHdrActive{false};
    std::atomic<int> m_videoW{0};
    std::atomic<int> m_videoH{0};
    std::atomic<bool> m_resumeChecked{false};
    std::atomic<int64_t> m_lastResumeSaveMs{0};
    QString m_lastResumeUri;
    int64_t m_lastResumeTimeUs = -1;

    int m_nextItemId = 10;
    bool m_eqEnabled = false;
    double m_eqPreamp = 0.0;
    QString m_eqBands;
    bool m_loudnormEnabled = false;
    QString m_customAf;

    bool m_flipH = false;
    bool m_flipV = false;
    bool m_vsrUserEnabled = true;
    bool m_vsrAutoOnlyUpscale = true;
    double m_vsrScale = 2.0;
    QString m_vsrMode = "nvidia";
    bool m_trueHdrEnabled = false;
    QString m_customVf;

    int m_arIdx = 0;
    int m_cropIdx = 0;
    int m_zoomIdx = 0;
    int m_deintState = 0;
    int m_abLoopState = 0;
    int m_cropTop = 0, m_cropBottom = 0, m_cropLeft = 0, m_cropRight = 0;
    bool m_autoscale = true;
    int m_chapterCount = 0;
    int m_currentChapter = -1;
    bool m_compressorEnabled = false;
    bool m_spatializerEnabled = false;
};

#endif
