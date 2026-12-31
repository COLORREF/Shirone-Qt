pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: root
    clip: true

    property list<string> imageSources: []
    property bool darkMode: false
    property bool resident: false
    property bool playbackEnabled: false
    property bool reducedMotion: false
    required property int intervalMs
    required property int fadeDurationMs
    required property var motionStyle
    readonly property real zoomRange: motionStyle.maxZoom - motionStyle.minZoom
    property bool loadingFailed: false
    readonly property bool rotating: imageSources.length > 1 && !reducedMotion && !loadingFailed

    property int currentLayer: 0
    property int currentIndex: -1
    property int pendingIndex: 0
    property bool intervalElapsed: false
    property bool transitioning: false
    readonly property var layers: [front, back]

    function clear() {
        rotation.stop()
        crossfade.stop()
        transitioning = false
        currentLayer = 0
        currentIndex = -1
        pendingIndex = 0
        intervalElapsed = false
        for (const layer of layers) {
            layer.resetMotion()
            layer.opacity = 0
            layer.source = ""
        }
    }

    function reset() {
        if (loadingFailed)
            return
        clear()
        if (resident && imageSources.length > 0)
            front.source = imageSources[0]
    }

    function preload() {
        if (!rotating)
            return
        pendingIndex = (currentIndex + 1) % imageSources.length
        layers[1 - currentLayer].source = imageSources[pendingIndex]
    }

    function imageReady(layer) {
        if (loadingFailed)
            return
        if (currentIndex < 0 && layer === layers[currentLayer]) {
            currentIndex = pendingIndex
            layer.opacity = 1
            // 与 Shirone 的 immediate 路径一致：首图静止，切换后开始运镜。
            preload()
            if (rotating && playbackEnabled)
                rotation.restart()
        } else {
            advance()
        }
    }

    function advance() {
        const next = layers[1 - currentLayer]
        if (!rotating || currentIndex < 0 || !playbackEnabled || !intervalElapsed
                || transitioning || next.status !== Image.Ready)
            return
        // Shirone 切图时取消旧运镜（重置 transform），两图分别淡出和淡入。
        layers[currentLayer].resetMotion()
        currentLayer = 1 - currentLayer
        currentIndex = pendingIndex
        intervalElapsed = false
        transitioning = true
        next.startMotion(currentIndex)
        crossfade.restart()
        rotation.restart()
    }

    function finishTransition() {
        transitioning = false
        layers[1 - currentLayer].source = ""
        preload()
    }

    function stopAfterFailure() {
        // 不区分失败发生在哪一张：统一清空背景并停止，等待将来的手动重载。
        loadingFailed = true
        clear()
    }

    function updatePlayback() {
        if (!playbackEnabled || loadingFailed)
            return
        if (currentIndex >= 0 && rotating && !intervalElapsed && !rotation.running)
            rotation.start()
        advance()
    }

    onResidentChanged: {
        if (!resident) {
            // 只记住离开时的索引。清空 source 同时取消尚未完成的预取。
            const index = Math.max(0, currentIndex)
            clear()
            pendingIndex = index
        } else if (!loadingFailed && imageSources.length > 0) {
            front.source = imageSources[pendingIndex]
        }
    }
    onImageSourcesChanged: reset()
    onReducedMotionChanged: reset()
    onPlaybackEnabledChanged: updatePlayback()

    // 和运镜一起暂停，保留当前图片剩余的展示时间。
    PauseAnimation {
        id: rotation
        duration: root.intervalMs
        paused: running && !root.playbackEnabled
        onFinished: {
            root.intervalElapsed = true
            root.advance()
        }
    }

    ParallelAnimation {
        id: crossfade
        paused: running && !root.playbackEnabled
        NumberAnimation {
            target: root.layers[root.currentLayer]
            property: "opacity"
            from: 0
            to: 1
            duration: root.fadeDurationMs
            easing.type: Easing.BezierSpline
            easing.bezierCurve: root.motionStyle.fadeCurve
        }
        NumberAnimation {
            target: root.layers[1 - root.currentLayer]
            property: "opacity"
            from: 1
            to: 0
            duration: root.fadeDurationMs
            easing.type: Easing.BezierSpline
            easing.bezierCurve: root.motionStyle.fadeCurve
        }
        onFinished: root.finishTransition()
    }

    component BannerLayer: Item {
        id: slide
        anchors.fill: parent
        opacity: 0
        property alias source: image.source
        readonly property int status: image.status
        property int preset: 0
        property real progress: 0
        property bool motionEnabled: false
        readonly property real zoom: !motionEnabled ? 1
            : preset === 0 ? root.motionStyle.minZoom + root.zoomRange * progress
            : preset === 2 ? root.motionStyle.maxZoom - root.zoomRange * progress : root.motionStyle.panZoom

        function resetMotion() {
            motion.stop()
            motionEnabled = false
            progress = 0
        }

        function startMotion(index) {
            motion.stop()
            preset = index % 4
            progress = 0
            motionEnabled = true
            motion.start()
        }

        // CSS scale() translate() 的平移量也乘缩放倍率。
        transform: Translate {
            x: !slide.motionEnabled ? 0
                : slide.preset === 1 ? slide.width * slide.zoom * root.motionStyle.panDistance * (slide.progress - 0.5)
                : slide.preset === 3 ? slide.width * slide.zoom * root.motionStyle.panDistance * (0.5 - slide.progress) : 0
        }

        Image {
            id: image
            anchors.fill: parent
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            cache: false
            smooth: true
            scale: slide.zoom
            onStatusChanged: {
                if (status === Image.Ready) {
                    if (implicitWidth === 0 || implicitHeight === 0)
                        root.stopAfterFailure()
                    else
                        root.imageReady(slide)
                }
                else if (status === Image.Error)
                    root.stopAfterFailure()
            }
        }

        NumberAnimation {
            id: motion
            target: slide
            property: "progress"
            from: 0
            to: 1
            duration: root.intervalMs + root.fadeDurationMs
            paused: running && !root.playbackEnabled
            easing.type: Easing.BezierSpline
            easing.bezierCurve: root.motionStyle.motionCurve
        }
    }

    BannerLayer { id: front; objectName: "bannerFront" }
    BannerLayer { id: back; objectName: "bannerBack" }

    Rectangle {
        anchors.fill: parent
        color: "black"
        opacity: root.motionStyle.overlayOpacity * (root.darkMode ? 1 : root.motionStyle.lightOverlayFactor)
    }
}
