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
        id: controller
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
    
    palette.window: "#eaeaea"
    palette.windowText: "#111111"
    palette.text: "#111111"
    palette.button: "#dddddd"
    palette.buttonText: "#111111"
    palette.base: "#ffffff"
    palette.highlight: "#333333"
    palette.highlightedText: "#ffffff"

    onClosing: function(close) {
        if (controller.busy)
            close.accepted = false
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
