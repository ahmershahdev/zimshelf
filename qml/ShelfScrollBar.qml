// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls

ScrollBar {
    id: bar

    policy: ScrollBar.AsNeeded
    visible: size < 1
    implicitWidth: 16
    implicitHeight: 48
    leftPadding: 5
    rightPadding: 5
    minimumSize: availableHeight > 0 ? Math.min(1, 35 / availableHeight) : 0
    hoverEnabled: true

    background: Rectangle {
        x: 5
        width: 6
        height: bar.height
        radius: 3
        color: "#17221c"
    }

    contentItem: Rectangle {
        radius: 3
        color: bar.pressed ? "#f0d099" : bar.hovered ? "#d6b778" : "#917e55"
    }
}
