import QtQuick 2.0
import uk.co.piggz.amazfish 1.0
import "../components/"
import "../components/platform"

PagePL {
    id: page
    title: qsTr("Sleep")

    property alias day: nav.day
    // The last night of the summary graph; null until the graph has data
    property var lastPoint: graphSleepSummary.data && graphSleepSummary.data.length > 0
                            ? graphSleepSummary.data[graphSleepSummary.data.length - 1] : null
    // Stages of the last night that have a duration
    readonly property var stages: stageList(lastPoint)
    readonly property real sleepTotal: lastPoint ? lastPoint.y + lastPoint.z + lastPoint.a : 0
    readonly property real stagesTotal: lastPoint ? sleepTotal + lastPoint.b : 0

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
            width: parent.width
            font.pixelSize: page.stagesTotal > 0 ? styler.themeFontSizeExtraLarge * 2 : styler.themeFontSizeExtraLarge
            horizontalAlignment: Text.AlignHCenter
            text: page.stagesTotal > 0 ? decimalToHourMin(page.sleepTotal) : qsTr("No sleep data")
        }

        LabelPL {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            visible: page.stagesTotal > 0
            text: qsTr("Total sleep")
        }

        // Only Zepp OS watches give a score and a heart rate
        LabelPL {
            id: lblSleepScoreLastnight
            width: parent.width
            font.pixelSize: styler.themeFontSizeLarge
            horizontalAlignment: Text.AlignHCenter
            visible: text !== ""
            text: scoreText(page.lastPoint)
        }

        // Share of each stage in the night
        Row {
            id: stageBar
            x: styler.themePaddingLarge
            width: parent.width - 2 * styler.themePaddingLarge
            height: styler.themePaddingLarge
            visible: page.stagesTotal > 0

            Repeater {
                model: page.stages
                Rectangle {
                    width: stageBar.width * modelData.hours / page.stagesTotal
                    height: stageBar.height
                    color: modelData.color
                    border.color: modelData.border
                    border.width: 1
                }
            }
        }

        // One row per stage with a duration; the colors of light and deep sleep are the ones of the graph
        Column {
            x: styler.themePaddingLarge
            width: parent.width - 2 * styler.themePaddingLarge
            spacing: styler.themePaddingSmall

            Repeater {
                model: page.stages
                Item {
                    width: parent.width
                    height: stageName.height

                    Rectangle {
                        id: swatch
                        anchors.left: parent.left
                        anchors.verticalCenter: parent.verticalCenter
                        width: styler.themeFontSizeMedium
                        height: width
                        radius: width / 4
                        color: modelData.color
                        border.color: modelData.border
                        border.width: 1
                    }
                    LabelPL {
                        id: stageName
                        anchors.left: swatch.right
                        anchors.leftMargin: styler.themePaddingMedium
                        anchors.verticalCenter: parent.verticalCenter
                        font.pixelSize: styler.themeFontSizeLarge
                        text: modelData.name
                    }
                    LabelPL {
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        font.pixelSize: styler.themeFontSizeLarge
                        //: Duration of a sleep stage (hours:minutes) and its share of the night in percent
                        text: qsTr("%1 (%2 %)").arg(decimalToHourMin(modelData.hours))
                                               .arg(Math.round(modelData.hours * 100 / page.stagesTotal))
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

    function stageList(point) {
        var list = [];
        if (!point) {
            return list;
        }
        if (point.y > 0) {
            list.push({ "name": qsTr("Light Sleep"), "hours": point.y, "color": styler.themeHighlightColor,
                        "border": styler.themeHighlightColor });
        }
        if (point.z > 0) {
            list.push({ "name": qsTr("Deep Sleep"), "hours": point.z, "color": styler.themeSecondaryHighlightColor,
                        "border": styler.themeSecondaryHighlightColor });
        }
        if (point.a > 0) {
            var rem = Qt.lighter(styler.themeSecondaryHighlightColor, 1.6);
            list.push({ "name": qsTr("REM Sleep"), "hours": point.a, "color": rem, "border": rem });
        }
        if (point.b > 0) {
            list.push({ "name": qsTr("Awake"), "hours": point.b, "color": "transparent",
                        "border": styler.themeHighlightColor });
        }
        return list;
    }

    function scoreText(point) {
        var parts = [];
        if (point && point.score > 0) {
            parts.push(qsTr("Score %1").arg(point.score));
        }
        if (point && point.hr > 0) {
            parts.push(qsTr("%1 bpm").arg(point.hr));
        }
        return parts.join("  ·  ");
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
