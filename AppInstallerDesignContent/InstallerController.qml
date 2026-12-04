import QtQuick
import QtQuick.Controls
import QtQuick.Window

Item {
    id: root

    property bool createDesktopShortcut: false
    property bool launchAfterInstall: true
    property string selectedInstallPath: ""

    Screen01 {
        id: installer
        anchors.fill: parent
    }

    Connections {
        target: installer.customizeButton

        function onClicked() {
            installer.state = "Customize"
        }
    }

    Connections {
        target: installer.minimizeControl

        function onClicked() {
            root.Window.window.showMinimized()
        }
    }

    Connections {
        target: installer.closeControl

        function onClicked() {
            root.Window.window.close()
        }
    }

    Connections {
        target: installer.installButton

        function onClicked() {
            if (installer.state === "Success") {

                root.launchAfterInstall =
                        installer.shortcutCheckBox.checked

                if (root.launchAfterInstall) {
                    console.log("Launching application...")
                }

                root.Window.window.close()

            } else if (installer.state !== "Installing") {

                root.createDesktopShortcut =
                        installer.shortcutCheckBox.checked

                root.selectedInstallPath =
                        installer.installationPath.text

                installer.installationProgress.value = 0
                installer.state = "Installing"

                installAnimation.restart()
            }
        }
    }

    NumberAnimation {
        id: installAnimation

        target: installer.installationProgress
        property: "value"

        from: 0
        to: 100

        duration: 8000
        easing.type: Easing.Linear

        onFinished: {
            installer.state = "Success"
            installer.shortcutCheckBox.checked = true
        }
    }

    Connections {
        target: installer.installationProgress

        function onValueChanged() {
            if (installer.state === "Installing") {
                installer.installationStatus.text =
                        "INSTALLING " +
                        Math.floor(
                            installer.installationProgress.value
                        ) + "%"
            }
        }
    }
}
