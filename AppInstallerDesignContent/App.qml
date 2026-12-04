import QtQuick
import QtQuick.Controls
import QtQuick.Window

Window {
    id: window

    width: 809
    height: 416

    minimumWidth: 809
    maximumWidth: 809
    minimumHeight: 416
    maximumHeight: 416

    visible: true
    flags: Qt.Window | Qt.FramelessWindowHint

    property bool uninstallMode:
        Qt.application.arguments.indexOf("--uninstall") !== -1

    title: uninstallMode
           ? qsTr("Addons Maker Ultimate Uninstaller")
           : qsTr("Addons Maker Ultimate Setup")

    Loader {
        id: wizardLoader
        anchors.fill: parent

        sourceComponent: window.uninstallMode
                         ? uninstallerComponent
                         : installerComponent
    }

    Component {
        id: installerComponent

        InstallerController {}
    }

    Component {
        id: uninstallerComponent

        UninstallerController {}
    }

    MouseArea {
        anchors.top: parent.top
        anchors.left: parent.left

        width: parent.width - 80
        height: 40

        onPressed: {
            window.startSystemMove()
        }
    }
}
