// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls

Button {
    id: button

    property bool primary: false
    property bool current: false
    property int labelAlignment: Text.AlignHCenter
    readonly property bool labelTruncated: label.truncated

    implicitHeight: 42
    horizontalPadding: 14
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
        color: !button.enabled ? "#65728b" : button.primary ? button.palette.highlightedText : button.palette.buttonText
    }

    background: Rectangle {
        radius: 10
        border.width: button.visualFocus || button.current ? 2 : 1
        border.color: button.visualFocus || button.current || (button.primary && button.enabled)
            ? button.palette.highlight : button.palette.mid
        color: !button.enabled ? button.palette.alternateBase
            : button.primary ? (button.down ? button.palette.dark : button.palette.highlight)
            : button.down ? button.palette.light : button.hovered ? button.palette.button : button.palette.base
    }
}
