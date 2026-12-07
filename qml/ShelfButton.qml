// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls

Button {
    id: button

    property bool primary: false
    property bool current: false
    property int labelAlignment: Text.AlignHCenter
    readonly property bool labelTruncated: label.truncated

    implicitHeight: 44
    horizontalPadding: 15
    hoverEnabled: true
    font.pixelSize: 14
    font.weight: Font.DemiBold

    contentItem: Text {
        id: label
        text: button.text
        font: button.font
        horizontalAlignment: button.labelAlignment
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        color: !button.enabled ? "#78847a" : button.primary ? "#172019" : "#efece2"
    }

    background: Rectangle {
        radius: 9
        border.width: button.visualFocus || button.current ? 2 : 1
        border.color: button.visualFocus || button.current ? "#f4d28d"
            : button.primary && button.enabled ? "#e8c588" : "#465349"
        color: {
            if (!button.enabled)
                return "#222f27"
            if (button.primary)
                return button.down ? "#c9a76b" : button.hovered ? "#f3d59a" : "#e8c588"
            return button.down ? "#334039" : button.hovered ? "#27342d" : "#1b2520"
        }
    }
}
