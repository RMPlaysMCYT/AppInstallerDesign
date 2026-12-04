import QtQuick
import QtQuick.Controls
import QtQuick.Window

Item {
    id: root

    property bool removeApplicationSettings: false

    Screen02 {
        id: uninstaller
        anchors.fill: parent
    }

    Connections {
        target: uninstaller.uninstallButton

        function onClicked() {
            if (uninstaller.state === "Success") {
                root.Window.window.close()

            } else if (uninstaller.state !== "Uninstalling") {

                root.removeApplicationSettings =
                        uninstaller.removeSettingsCheckBox.checked

                uninstaller.uninstallationProgress.value = 0
                uninstaller.state = "Uninstalling"

                uninstallAnimation.restart()
            }
        }
    }

    Connections {
        target: uninstaller.minimizeControl

        function onClicked() {
            root.Window.window.showMinimized()
        }
    }

    Connections {
        target: uninstaller.closeControl

        function onClicked() {
            root.Window.window.close()
        }
    }

    NumberAnimation {
        id: uninstallAnimation

        target: uninstaller.uninstallationProgress
        property: "value"

        from: 0
        to: 100

        duration: 5000
        easing.type: Easing.Linear

        onFinished: {
            uninstaller.state = "Success"
        }
    }

    Connections {
        target: uninstaller.uninstallationProgress

        function onValueChanged() {
            if (uninstaller.state === "Uninstalling") {
                uninstaller.uninstallationStatus.text =
                        "UNINSTALLING " +
                        Math.floor(
                            uninstaller.uninstallationProgress.value
                        ) + "%"
            }
        }
    }
}
