import QtQuick 2.0
import "./platform"

Tile {
    text: qsTr("PAI")

    contentItem: PercentCircle {
        id: paiCircle
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: styler.themePaddingLarge
        size: Math.min(parent.width - styler.themeHorizontalPageMargin * 4, parent.height - anchors.topMargin)
        widthRatio: 0.08

        Item {
            anchors.centerIn: parent
            height: lblPAITotal.height + lblPAIToday.height + styler.themePaddingSmall
            width: Math.max(lblPAITotal.width, lblPAIToday.width)

            LabelPL {
                id: lblPAITotal
                anchors {
                    horizontalCenter: parent.horizontalCenter
                    bottom: paiCenterItem.top
                }
                color: styler.themePrimaryColor
                font.pixelSize: Math.min(styler.themeFontSizeHuge, Math.round(paiCircle.size * 0.2))
                verticalAlignment: Text.AlignVCenter
            }

            Item {
                id: paiCenterItem
                width: 1
                height: 1
                anchors.centerIn: parent
            }

            LabelPL {
                id: lblPAIToday
                anchors {
                    horizontalCenter: parent.horizontalCenter
                    top: paiCenterItem.bottom
                    topMargin: styler.themePaddingSmall
                }
                color: styler.themePrimaryColor
                font.pixelSize: styler.themeFontSizeMedium
                verticalAlignment: Text.AlignVCenter
            }
        }
    }

    function update() {
        console.log("Refreshing PAI");
        PaiModel.update();

        var maybeToday = PaiModel.get(PaiModel.rowCount() - 1);
        if (typeof maybeToday.pai_total == "undefined") {
            return;
        }

        var pai_total = maybeToday.pai_total.toFixed(1);
        lblPAITotal.text = pai_total
        paiCircle.percent = pai_total / 200 //200 Is a pretty high target, usually > 100 is good

        if (pai_total < 50 ) {
            paiCircle.gradientColor = "orange"
        } else if (pai_total < 100 ) {
            paiCircle.gradientColor = "lightblue"
        } else {
            paiCircle.gradientColor = "lightgreen"
        }

        // pai_day comes from a QDate, so it is the start of that day in UTC
        if (maybeToday.pai_day.toISOString().substring(0, 10) === Qt.formatDate(new Date(), "yyyy-MM-dd")) {
            lblPAIToday.text = qsTr("today %1").arg(PaiModel.get(PaiModel.rowCount() - 1).pai_total_today.toFixed(1))
        } else {
            lblPAIToday.text = qsTr("today %1").arg("0.0")
        }
    }
}
