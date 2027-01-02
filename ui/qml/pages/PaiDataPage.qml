import QtQuick 2.0
import uk.co.piggz.amazfish 1.0
import QtQuick.Layouts 1.1
import "../components/"
import "../components/platform"

PagePL {
    id: page
    title: qsTr("PAI")

    property alias day: nav.day
    readonly property bool isToday: day.toDateString() === new Date().toDateString()
    readonly property string dayText: Qt.formatDate(day, Qt.DefaultLocaleShortDate)

    pageMenu: PageMenuPL {
        PageMenuItemPL {
            iconSource: styler.iconDownloadData !== undefined ? styler.iconDownloadData : ""
            text: qsTr("Download PAI")
            onClicked: DaemonInterfaceInstance.fetchData(Amazfish.TYPE_PAI);
        }
    }

    Component {
        id: paiColumnDelegate
        Column {
            id: item
            property real value
            property int time
            property color fillColor
            property string name
            Rectangle {
                width: styler.themeItemSizeLarge
                height: width
                radius: width / 2
                color: fillColor
                Text {
                    id: txtLow
                    anchors.centerIn: parent
                    anchors.fill: parent
                    anchors.margins: parent.width / 10
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    font.pixelSize: parent.height / 2
                    fontSizeMode: Text.HorizontalFit
                    text: value.toFixed(1)
                }
            }
            LabelPL {
                id: txtTimeLow
                font.pixelSize: styler.themeFontSizeLarge
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("%1 min").arg(time)
            }
            LabelPL {
                font.pixelSize: styler.themeFontSizeSmall
                color: styler.themeSecondaryColor
                anchors.horizontalCenter: parent.horizontalCenter
                text: name
            }
        }
    }

    Column {
        id: column
        x: styler.themeHorizontalPageMargin
        width: parent.width - 2 * x
        anchors.top: parent.top
        anchors.margins: styler.themePaddingMedium
        spacing: styler.themePaddingLarge

        DateNavigation {
            id: nav
            onBackward: {
                var d = new Date(day);
                d.setDate(day.getDate() - 1);
                day = d;
            }
            onForward: {
                var d = new Date(day);
                d.setDate(day.getDate() + 1);
                day = d;
            }
            onDayChanged: {
                updateData();
            }
        }


        //PAI 7 day chart
        ChartCard {
            title: qsTr("PAI")
            info: qsTr("Last 7 Days")
            onClicked: updateData()

            GraphData {
                id: graphPAI
                anchors.margins: styler.themePaddingLarge
                graphHeight: 300
                axisX.mask: ""

                axisY.units: ""
                graphType: bar
                timeSeries: false
                goalValue: 100

                // the levels of the PAI tile; 100 is the goal
                colorMap: [
                    {"limit": 49.9, "color": styler.chartPaiLowColor},
                    {"limit": 99.9, "color": styler.chartPaiMediumColor},
                ]
                defaultColor: styler.chartPaiHighColor

                minY: 0
                maxY: Math.max(120, Math.ceil(suggestedMaxY / 20) * 20)
                valueConverter: function(value) {
                    return value.toFixed(0);
                }
                onClicked: {
                    updateData();
                }
            }

            ChartKey {
                items: [
                    { "color": styler.chartPaiHighColor, "label": qsTr("Goal reached") },
                    { "color": styler.chartPaiMediumColor, "label": qsTr("Below goal") },
                    { "color": styler.chartPaiLowColor, "label": qsTr("Below 50") },
                    { "color": styler.chartGoalColor, "label": qsTr("Goal 100"), "line": true }
                ]
            }
        }

        LabelPL {
            id: lblNowHeading
            font.pixelSize: styler.themeFontSizeExtraLarge
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width
            text: isToday ? qsTr("Now") : qsTr("On %1").arg(dayText)
            horizontalAlignment: Text.AlignHCenter
        }

        LabelPL {
            id: lblNow
            font.pixelSize: styler.themeFontSizeExtraLarge * 2
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width
            text: PaiModel.get(PaiModel.rowCount() - 1).pai_total_today
            horizontalAlignment: Text.AlignHCenter
        }

        LabelPL {
            id: lblTodayHeading
            font.pixelSize: styler.themeFontSizeExtraLarge
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width
            text: isToday ? qsTr("Earned Today") : qsTr("Earned on %1").arg(dayText)
            horizontalAlignment: Text.AlignHCenter
        }

        LabelPL {
            id: lblToday
            font.pixelSize: styler.themeFontSizeExtraLarge * 2
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
        }

        Row {
            width: childrenRect.width
            height: childrenRect.height
            anchors.horizontalCenter: parent.horizontalCenter

            spacing: styler.themePaddingLarge * 2

            Loader {
                sourceComponent: paiColumnDelegate
                id: low
                Component.onCompleted: {
                    low.item.fillColor = "#f1c984"
                    //: PAI from minutes of a low heart rate
                    low.item.name = qsTr("Low")
                }
            }
            Loader {
                sourceComponent: paiColumnDelegate
                id: moderate

                Component.onCompleted: {
                    moderate.item.fillColor = "#5fc5dc"
                    moderate.item.name = qsTr("Moderate")
                }
            }
            Loader {
                sourceComponent: paiColumnDelegate
                id: high
                Component.onCompleted: {
                    high.item.fillColor = "#32a32d"
                    high.item.name = qsTr("High")
                }
            }
        }

    }

    Component.onCompleted: {
        day = new Date();
        updateData();
    }

    function updateData() {
        PaiModel.update(day);
        var data = [];

        for(var i = 0; i < PaiModel.rowCount(); i++) {
            var rec = {
                x: PaiModel.get(i).pai_day.getTime() / 1000,
                y: PaiModel.get(i).pai_total
            }
            data.push(rec);
        }
        graphPAI.setPoints(data);

        var maybeToday = PaiModel.get(PaiModel.rowCount() - 1);
        if (typeof maybeToday.pai_total == "undefined") {
            return;
        }

        lblNow.text = maybeToday.pai_total.toFixed(1)

        var now = new Date(day);
        now.setHours(0,0,0,0);
        var latest = maybeToday.pai_day;
        latest.setHours(0,0,0,0);

        if (maybeToday.pai_day.getTime() === now.getTime()) {
            lblToday.text = PaiModel.get(PaiModel.rowCount() - 1).pai_total_today.toFixed(1)
            low.item.value = maybeToday.pai_low;
            moderate.item.value = maybeToday.pai_moderate;
            high.item.value = maybeToday.pai_high;
            low.item.time = maybeToday.pai_time_low;
            moderate.item.time = maybeToday.pai_time_moderate;
            high.item.time = maybeToday.pai_time_high;
        } else {
            console.log("latest PAI record is not today");
            lblToday.text = 0.0
            low.item.value = 0
            moderate.item.value = 0
            high.item.value = 0
            low.item.time = "0"
            moderate.item.time = "0"
            high.item.time = "0"
        }
    }
}
