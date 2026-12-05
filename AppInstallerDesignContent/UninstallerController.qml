import QtQuick
import QtQuick.Controls
import QtQuick.Window

Item {
    id: root

    // The corresponding C++ entry point must expose this context property.
    readonly property var backend: typeof uninstallerBackend !== "undefined" ? uninstallerBackend : null
    property bool busy: false
    property string currentStatus: ""

    property bool removeApplicationSettings: false

    function showError(message) {
        errorMessage.text = message
        errorDialog.open()
    }

    function updateStatus() {
        const percent = Math.floor(uninstaller.uninstallationProgress.value)
        const label = currentStatus.length > 0 ? currentStatus : qsTr("UNINSTALLING")
        uninstaller.uninstallationStatus.text = label + " (" + percent + "%)"
    }

    function failOperation(message) {
        busy = false
        uninstaller.state = ""
        showError(message)
    }

    Screen02 {
        id: uninstaller
        anchors.fill: parent
    }

    Connections {
        target: uninstaller.minimizeControl
        function onClicked() {
            if (root.Window.window)
                root.Window.window.showMinimized()
        }
    }

    Connections {
        target: uninstaller.closeControl
        function onClicked() {
            if (!root.busy && root.Window.window)
                root.Window.window.close()
        }
    }

    Connections {
        target: uninstaller.uninstallButton
        function onClicked() {
            if (root.busy)
                return
            if (uninstaller.state === "Success") {

                if (root.Window.window)
                    root.Window.window.close()
                return
            }

            if (!root.backend || typeof root.backend.startUninstall !== "function") {
                root.showError(qsTr("The C++ backend is unavailable. Run the compiled application with its backend registered."))
                return
            }

            root.removeApplicationSettings = uninstaller.removeSettingsCheckBox.checked

            root.busy = true
            root.currentStatus = qsTr("Preparing...")
            uninstaller.uninstallationProgress.value = 0
            uninstaller.state = "Uninstalling"
            root.updateStatus()

            try {
                root.backend.startUninstall(root.removeApplicationSettings)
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
            uninstaller.uninstallationProgress.value = Math.max(0, Math.min(100, progress))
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
            uninstaller.uninstallationProgress.value = 100
            uninstaller.state = "Success"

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
