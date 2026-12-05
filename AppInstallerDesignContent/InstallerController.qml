import QtQuick
import QtQuick.Controls
import QtQuick.Window
import QtQuick.Dialogs

Item {
    id: root

    // The corresponding C++ entry point must expose this context property.
    readonly property var backend: typeof installerBackend !== "undefined" ? installerBackend : null
    property bool busy: false
    property string currentStatus: ""

    property bool createDesktopShortcut: false
    property bool launchAfterInstall: true
    property string selectedInstallPath: ""
    property string returnState: ""

    function initializePath() {
        if (backend && typeof backend.defaultInstallPath === "function") {
            try {
                const path = backend.defaultInstallPath()
                if (path && installer.installationPath.text.trim().length === 0)
                    installer.installationPath.text = path
            } catch (error) {
                showError(String(error))
            }
        }
    }

    function formatBytes(bytes) {
        return bytes >= 1073741824 ? (bytes / 1073741824).toFixed(2) + " GiB" : (bytes / 1048576).toFixed(1) + " MiB"
    }
    function refreshDisk() {
        if (!backend || busy || installer.state !== "Customize") return
        const info = backend.diskInformation(installer.installationPath.text)
        installer.diskStatus.text = info.valid ?
            qsTr("App: %1   Required: %2   Free: %3   After: ~%4").arg(formatBytes(info.installedBytes)).arg(formatBytes(info.requiredBytes)).arg(formatBytes(info.availableBytes)).arg(formatBytes(Math.max(0, info.availableBytes - info.installedBytes))) : qsTr("Disk information unavailable")
        const temp = info.tempRequiredBytes > 0 ? qsTr(" Temporary drive needs %1 (free %2).").arg(formatBytes(info.tempRequiredBytes)).arg(formatBytes(info.tempAvailableBytes)) : ""
        installer.diskWarning.text = (info.error || "") + temp
        installer.installButton.enabled = info.valid && info.sufficient
    }
    Timer { id: diskDelay; interval: 250; onTriggered: root.refreshDisk() }
    Timer { interval: 2000; running: installer.state === "Customize" && !root.busy; repeat: true; onTriggered: root.refreshDisk() }
    Connections {
        target: installer.installationPath
        function onTextChanged() { diskDelay.restart() }
    }
    FolderDialog {
        id: destinationDialog
        title: qsTr("Choose parent installation folder")
        onAccepted: {
            if (root.backend) installer.installationPath.text = root.backend.installPathFromFolder(selectedFolder)
        }
    }
    Connections {
        target: installer.browseButton
        function onClicked() { destinationDialog.open() }
    }
    Component.onCompleted: initializePath()
    onBackendChanged: Qt.callLater(initializePath)

    function showError(message) {
        errorMessage.text = message
        errorDialog.open()
    }

    function updateStatus() {
        const percent = Math.floor(installer.installationProgress.value)
        const label = currentStatus.length > 0 ? currentStatus : qsTr("INSTALLING")
        installer.installationStatus.text = label + " (" + percent + "%)"
    }

    function failOperation(message) {
        busy = false
        installer.state = returnState
        installer.installButton.enabled = true
        refreshDisk()
        showError(message)
    }

    Screen01 {
        id: installer
        anchors.fill: parent
    }

    Connections {
        target: installer.minimizeControl
        function onClicked() {
            if (root.Window.window)
                root.Window.window.showMinimized()
        }
    }

    Connections {
        target: installer.closeControl
        function onClicked() {
            if (!root.busy && root.Window.window)
                root.Window.window.close()
        }
    }

    Connections {
        target: installer.customizeButton
        function onClicked() {
            if (!root.busy) {
                installer.state = "Customize"
                root.refreshDisk()
            }
        }
    }

    Connections {
        target: installer.installButton
        function onClicked() {
            if (root.busy)
                return
            if (installer.state === "Success") {

                root.launchAfterInstall = installer.shortcutCheckBox.checked
                if (root.launchAfterInstall) {
                    try {
                        if (!root.backend || !root.backend.launchApplication()) {
                            root.showError(qsTr("The application could not be launched. Uncheck the launch option to finish."))
                            return
                        }
                    } catch (error) {
                        root.showError(String(error))
                        return
                    }
                }

                if (root.Window.window)
                    root.Window.window.close()
                return
            }

            if (!root.backend || typeof root.backend.startInstall !== "function") {
                root.showError(qsTr("The C++ backend is unavailable. Run the compiled application with its backend registered."))
                return
            }

            root.returnState = installer.state
            root.selectedInstallPath = installer.installationPath.text.trim()
            if (root.selectedInstallPath.length === 0) {
                installer.state = "Customize"
                root.showError(qsTr("Please enter an installation directory."))
                return
            }
            const disk = root.backend.diskInformation(root.selectedInstallPath)
            if (!disk.valid || !disk.sufficient) {
                installer.state = "Customize"
                root.refreshDisk()
                root.showError(disk.error || qsTr("Insufficient free space."))
                return
            }
            root.createDesktopShortcut = installer.shortcutCheckBox.checked

            root.busy = true
            root.currentStatus = qsTr("Preparing...")
            installer.installationProgress.value = 0
            installer.state = "Installing"
            root.updateStatus()

            try {
                root.backend.startInstall(root.selectedInstallPath, root.createDesktopShortcut)
            } catch (error) {
                root.failOperation(String(error))
            }
        }
    }

    Connections {
        target: root.backend

        function onProgressChanged(progress) {
            if (!root.busy)
                return
            installer.installationProgress.value = Math.max(0, Math.min(100, progress))
            root.updateStatus()
        }

        function onStatusChanged(status) {
            if (!root.busy)
                return
            root.currentStatus = status
            root.updateStatus()
        }

        function onCompleted() {
            if (!root.busy)
                return
            installer.installationProgress.value = 100
            installer.state = "Success"
            installer.installButton.enabled = true
            installer.shortcutCheckBox.checked = true

            root.busy = false
        }

        function onFailed(error) {
            if (root.busy)
                root.failOperation(error)
        }
    }

    Dialog {
        id: errorDialog
        anchors.centerIn: parent
        width: 460
        modal: true
        title: qsTr("Operation failed")
        standardButtons: Dialog.Ok

        contentItem: Label {
            id: errorMessage
            wrapMode: Text.WordWrap
        }
    }
}
