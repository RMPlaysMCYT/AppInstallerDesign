pragma Singleton

import QtQuick

QtObject {
    readonly property int width: 809
    readonly property int height: 416

    readonly property color backgroundColor: "#EAEAEA"

    readonly property font font: Qt.font({
        family: "Inter",
        pixelSize: 16
    })

    readonly property font largeFont: Qt.font({
        family: "Inter",
        pixelSize: 24
    })
}