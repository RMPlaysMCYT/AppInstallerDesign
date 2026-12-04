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

    title: qsTr("Addons Maker Ultimate Uninstaller")

    flags: Qt.Window | Qt.FramelessWindowHint

    UninstallerController {
        anchors.fill: parent
    }

    FontLoader {
        id: interFont
        source: "fonts/Inter-VariableFont_opsz,wght.ttf"
    }

    FontLoader {
        id: interItalicFont
        source: "fonts/Inter-Italic-VariableFont_opsz,wght.ttf"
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
