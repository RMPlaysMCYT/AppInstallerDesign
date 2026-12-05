

/*
This is a UI file (.ui.qml) that is intended to be edited in Qt Design Studio only.
It is supposed to be strictly declarative and only uses a subset of QML. If you edit
this file manually, you might introduce QML code that is not supported by Qt Design Studio.
Check out https://doc.qt.io/qtcreator/creator-quick-ui-forms.html for details on .ui.qml files.
*/
import QtQuick
import QtQuick.Controls
import AppInstallerDesign

Rectangle {
    id: rectangle1
    width: 809
    height: 416

    property alias uninstallButton: button
    property alias uninstallationProgress: progressBar
    property alias removeSettingsCheckBox: checkBox
    property alias uninstallationStatus: text1

    property alias minimizeControl: minimizeButton
    property alias closeControl: closeButton

    color: Constants.backgroundColor

    Text {
        text: qsTr("Addons Maker")
        font.styleName: "Bold"
        anchors.verticalCenterOffset: -161
        anchors.horizontalCenterOffset: -169
        font.pointSize: 48
        font.family: "Inter"
        anchors.centerIn: parent
    }

    Rectangle {
        id: rectangle
        x: 0
        y: 295
        width: 809
        height: 121
        color: "#ffffff"

        Button {
            id: button
            x: 635
            y: 41
            width: 150
            height: 40
            text: qsTr("UNINSTALL")
            highlighted: true
            checkable: false
            display: AbstractButton.TextBesideIcon
            flat: false
        }

        ProgressBar {
            id: progressBar
            x: 591
            y: 68
            visible: false

            from: 0
            to: 100
            value: 0
        }
    }

    Text {
        text: qsTr("Ultimate")
        horizontalAlignment: Text.AlignLeft
        font.styleName: "Bold"
        font.pointSize: 48
        font.family: "Inter"
        anchors.verticalCenterOffset: -93
        anchors.horizontalCenterOffset: -266
        anchors.centerIn: parent
    }

    Image {
        id: image
        x: 8
        y: 175
        width: 261
        height: 155
        source: "images/image.png"
        fillMode: Image.PreserveAspectFit
    }

    Text {
        id: text2
        x: 28
        y: 314
        text: qsTr("Would you like to remove this application and its components?")
        font.pixelSize: 16
        font.family: "Inter"
    }

    CheckBox {
        id: checkBox
        x: 21
        y: 336
        text: qsTr("Application settings will be preserved")
        enabled: false
        checked: false
        transformOrigin: Item.Center
    }

    Text {
        id: text1
        x: 21
        y: 340
        visible: false
        text: qsTr("Text")
        font.pixelSize: 12
    }

    Button {
        id: closeButton
        x: 769
        y: 0
        width: 40
        height: 40
        text: qsTr("×")
        font.pixelSize: 22
        font.bold: true
        font.family: "Inter"
        flat: true
        hoverEnabled: true
        clip: false

        background: Rectangle {
            id: rectangle2
            x: 0
            y: 0
            width: 40
            height: 40
            color: closeButton.down ? "#B91C1C" : closeButton.hovered ? "#E81123" : "transparent"
        }

        contentItem: Text {
            text: closeButton.text
            font: closeButton.font
            color: closeButton.hovered || closeButton.down ? "#ffffff" : "#222222"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    Button {
        id: minimizeButton
        x: 729
        y: 0
        width: 40
        height: 40
        text: qsTr("-")
        font.pixelSize: 22
        font.family: "Inter"
        flat: true
        hoverEnabled: true
        clip: false

        background: Rectangle {
            color: minimizeButton.down ? "#BDBDBD" : minimizeButton.hovered ? "#D6D6D6" : "transparent"
        }

        contentItem: Text {
            text: minimizeButton.text
            font: minimizeButton.font
            color: "#222222"

            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    Text {
        text: qsTr("Best Minecraft Bedrock Toolkit for Creators")
        horizontalAlignment: Text.AlignLeft
        font.styleName: "Bold"
        font.pointSize: 24
        font.family: "Inter"
        anchors.verticalCenterOffset: -41
        anchors.horizontalCenterOffset: -55
        anchors.centerIn: parent
    }

    Text {
        id: text3
        x: 21
        y: 348
        visible: false
        text: qsTr("Text")
        font.pixelSize: 12
    }

    states: [
        State {
            name: "Uninstalling"

            PropertyChanges {
                target: checkBox
                visible: false
            }

            PropertyChanges {
                target: button
                visible: false
            }

            PropertyChanges {
                target: text1
                x: 27
                y: 323
                width: 390
                height: 48
                visible: true
                text: qsTr("UNINSTALLING")
                font.pixelSize: 18
                wrapMode: Text.WordWrap
                font.styleName: "Bold"
                font.family: "Inter"
            }

            PropertyChanges {
                target: progressBar
                x: 428
                y: 68
                width: 363
                height: 20
                visible: true
            }

            PropertyChanges {
                target: text2
                visible: false
            }
        },
        State {
            name: "Success"

            PropertyChanges {
                target: checkBox
                visible: false
            }

            PropertyChanges {
                target: button
                text: qsTr("FINISH")
            }

            PropertyChanges {
                target: text2
                visible: false
            }

            PropertyChanges {
                target: text3
                x: 11
                y: 316
                visible: true
                text: qsTr("Application files removed. Click Finish to complete post-exit cleanup. Your projects and settings are preserved.")
                width: 605
                height: 65
                wrapMode: Text.WordWrap
                font.pixelSize: 14
            }
        }
    ]
}
