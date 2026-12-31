import QtQuick 2.0
import "./platform"

// The key of a chart: items = [{ "color": ..., "label": ..., "line": true for a line, else a bar }]
Flow {
    id: key

    property var items: []

    width: parent ? parent.width : 0
    spacing: styler.themePaddingLarge

    Repeater {
        model: key.items

        Row {
            spacing: styler.themePaddingSmall

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: modelData.line ? styler.themeFontSizeSmall * 1.4 : styler.themeFontSizeSmall * 0.8
                height: modelData.line ? 2 : width
                radius: modelData.line ? 0 : width / 4
                color: modelData.color
            }
            LabelPL {
                text: modelData.label
                font.pixelSize: styler.themeFontSizeSmall
            }
        }
    }
}
