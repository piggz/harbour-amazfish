import QtQuick 2.0
import QtQuick.Layouts 1.1
import "./platform"

Tile {
    id: tile

    property int stepCount: 0
    property int stepGoal: 0

    value: stepGoal > 0 ? qsTr("%1 %").arg(Math.round(stepCount / stepGoal * 100)) : ""
    text: stepGoal > 0 ? qsTr("Steps - daily goal") : qsTr("Steps")

    contentItem: PercentCircle {
        id: stpsCircle
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: styler.themePaddingLarge
        size: Math.min(parent.width - styler.themeHorizontalPageMargin * 4, parent.height - anchors.topMargin)
        percent: stepCount ? stepCount / stepGoal : 0.06
        widthRatio: 0.08

        Item {
            anchors.centerIn: parent
            height: lblSteps.height + lblGoal.height + styler.themePaddingSmall
            width: Math.max(lblSteps.width, lblGoal.width)

            LabelPL {
                id: lblSteps
                anchors {
                    horizontalCenter: parent.horizontalCenter
                    bottom: centerItem.top
                }
                color: styler.themePrimaryColor
                font.pixelSize: Math.min(styler.themeFontSizeHuge, Math.round(stpsCircle.size * 0.2))
                verticalAlignment: Text.AlignVCenter
                text: stepCount.toLocaleString()
            }

            Item {
                id: centerItem
                width: 1
                height: 1
                anchors.centerIn: parent
            }

            LabelPL {
                id: lblGoal
                anchors {
                    horizontalCenter: parent.horizontalCenter
                    top: centerItem.bottom
                    topMargin: styler.themePaddingSmall
                }
                color: styler.themePrimaryColor
                font.pixelSize: styler.themeFontSizeMedium
                verticalAlignment: Text.AlignVCenter
                text: qsTr("of %1").arg(stepGoal.toLocaleString())
            }
        }

    }
}
