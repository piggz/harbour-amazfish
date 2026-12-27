import QtQuick 2.0
import uk.co.piggz.amazfish 1.0
import QtQuick.Layouts 1.1
import "../components/"
import "../components/platform"

PagePL {
    id: page
    title: qsTr("Sleep")

    property alias day: nav.day
    // The last night of the summary graph; null until the graph has data
    property var lastPoint: graphSleepSummary.data && graphSleepSummary.data.length > 0
                            ? graphSleepSummary.data[graphSleepSummary.data.length - 1] : null

    pageMenu: PageMenuPL {
        PageMenuItemPL {
            iconSource: styler.iconDownloadData !== undefined ? styler.iconDownloadData : ""
            text: qsTr("Download Sleep Date")
            onClicked: DaemonInterfaceInstance.fetchData(Amazfish.TYPE_SLEEP);
        }
    }

    Column {
        id: column
        width: parent.width
        anchors.top: parent.top
        anchors.margins: styler.themePaddingMedium
        spacing: styler.themePaddingMedium

        LabelPL {
            id: lblSleepLastnight
            font.pixelSize: styler.themeFontSizeExtraLarge * 2
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width
            text: qsTr("Total %1").arg(decimalToHourMin(graphSleepSummary.lastY + graphSleepSummary.lastZ))
            horizontalAlignment: Text.AlignHCenter
        }

        LabelPL {
            id: lblSleepScoreLastnight
            font.pixelSize: styler.themeFontSizeExtraLarge
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width
            text: qsTr("Score %1").arg(lastPoint ? lastPoint.score : "-")
            horizontalAlignment: Text.AlignHCenter
        }

        LabelPL {
            id: lblSleepHRLastnight
            font.pixelSize: styler.themeFontSizeExtraLarge
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width
            text: qsTr("Heartrate %1").arg(lastPoint ? lastPoint.hr : "-")
            horizontalAlignment: Text.AlignHCenter
        }

        GridLayout {
            columns: 2
            width: parent.width
            height: parent.height * 0.25
            rowSpacing: styler.themePaddingLarge
            columnSpacing: styler.themePaddingLarge

            //Light Sleep
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                height: Layout.preferredHeight
                border.color: "lightblue"
                border.width: 2
                radius: 5

                Column {
                    anchors.fill: parent
                    LabelPL {
                        id: lblLightSleepLastnight
                        font.pixelSize: styler.themeFontSizeExtraLarge
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: parent.width
                        text: decimalToHourMin(graphSleepSummary.lastY)
                        horizontalAlignment: Text.AlignHCenter
                    }
                    LabelPL {
                        id: lblLightSleepLastnightLabel
                        font.pixelSize: styler.themeFontSizeLarge
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: parent.width
                        text: qsTr("Light Sleep")
                        horizontalAlignment: Text.AlignHCenter
                    }
                }
            }

            //Deep Sleep
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                border.color: "darkblue"
                border.width: 2
                radius: 5

                Column {
                    anchors.fill: parent

                    LabelPL {
                        id: lblDeepSleepLastnight
                        font.pixelSize: styler.themeFontSizeExtraLarge
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: parent.width
                        text: lastPoint ? decimalToHourMin(lastPoint.z) : "-"
                        horizontalAlignment: Text.AlignHCenter
                    }
                    LabelPL {
                        id: lblDeepSleepLastnightLabel
                        font.pixelSize: styler.themeFontSizeLarge
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: parent.width
                        text: qsTr("Deep Sleep")
                        horizontalAlignment: Text.AlignHCenter
                    }
                }
            }

            //REM Sleep
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                border.color: "magenta"
                border.width: 2
                radius: 5

                Column {
                    anchors.fill: parent

                    LabelPL {
                        id: lblREMSleepLastnight
                        font.pixelSize: styler.themeFontSizeExtraLarge
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: parent.width
                        text: lastPoint ? decimalToHourMin(lastPoint.a) : "-"
                        horizontalAlignment: Text.AlignHCenter
                    }
                    LabelPL {
                        id: lblREMSleepLastnightLabel
                        font.pixelSize: styler.themeFontSizeLarge
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: parent.width
                        text: qsTr("REM Sleep")
                        horizontalAlignment: Text.AlignHCenter
                    }
                }
            }

            //Awakw
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                border.color: "red"
                border.width: 2
                radius: 5

                Column {
                    anchors.fill: parent

                    LabelPL {
                        id: lblAwakeSleepLastnight
                        font.pixelSize: styler.themeFontSizeExtraLarge
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: parent.width
                        text: lastPoint ? decimalToHourMin(lastPoint.b) : "-"
                        horizontalAlignment: Text.AlignHCenter
                    }
                    LabelPL {
                        id: lblAwakeSleepLastnightLabel
                        font.pixelSize: styler.themeFontSizeLarge
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: parent.width
                        text: qsTr("Awake")
                        horizontalAlignment: Text.AlignHCenter
                    }
                }
            }
        }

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
                updateGraphs();
            }
        }

        Graph {
            id: graphSleepSummary
            graphTitle: qsTr("Sleep Summary")
            graphHeight: 300

            //: Format for day on the sleep summary graph
            axisX.mask: qsTr("MM/dd")
            axisY.units: qsTr("Hours")
            type: DataSource.SleepSummary
            graphType: bar

            minY: 0
            maxY: 12
            valueConverter: function(value) {
                return value.toFixed(1);
            }
            onClicked: {
                updateGraph(day);
            }
        }
    }

    function updateGraphs() {
        graphSleepSummary.updateGraph(day);
    }

    function decimalToHourMin(decTime) {
        var totalMinutes = Math.round(decTime * 60);
        var hours = Math.floor(totalMinutes / 60);
        var minutes = (totalMinutes % 60);
        if (minutes < 10) {
            return hours + ":0" + minutes;
        }

        return hours + ":" + minutes;
    }

    Component.onCompleted: {
        day = new Date();
        updateGraphs();
    }
}
