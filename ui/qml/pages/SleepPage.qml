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
    // hours of sleep recommended for the age (National Sleep Foundation, AASM)
    readonly property var sleepRange: recommendedSleep()

    pageMenu: PageMenuPL {
        PageMenuItemPL {
            iconSource: styler.iconDownloadData !== undefined ? styler.iconDownloadData : ""
            text: qsTr("Download Sleep Date")
            onClicked: DaemonInterfaceInstance.fetchData(Amazfish.TYPE_SLEEP);
        }
    }

    Column {
        id: column
        x: styler.themeHorizontalPageMargin
        width: parent.width - 2 * x
        anchors.top: parent.top
        anchors.margins: styler.themePaddingMedium
        spacing: styler.themePaddingMedium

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

        ChartCard {
            //: Sleep of the night before an earlier day; %1 is the date of the evening
            title: isToday(day) ? qsTr("Last Night") : qsTr("Night of %1").arg(eveningText(day))
            onClicked: updateNight()

            Item {
                width: parent.width
                height: lblSleepLastnight.height

                LabelPL {
                    id: lblSleepLastnight
                    anchors.left: parent.left
                    font.pixelSize: page.stagesTotal > 0 ? styler.themeFontSizeExtraLarge * 2
                                                         : styler.themeFontSizeExtraLarge
                    text: page.stagesTotal > 0 ? decimalToHourMin(page.sleepTotal) : qsTr("No sleep data")
                }

                // the start and end of the night; only Zepp OS watches give a score and a heart rate
                Column {
                    anchors.right: parent.right
                    anchors.top: parent.top

                    LabelPL {
                        anchors.right: parent.right
                        visible: text !== ""
                        text: sleepTimes(graphSleepPhases.data)
                        color: styler.themeSecondaryColor
                        font.pixelSize: styler.themeFontSizeSmall
                    }
                    LabelPL {
                        anchors.right: parent.right
                        visible: page.lastPoint !== null && page.lastPoint.score > 0
                        text: visible ? qsTr("Score: %1").arg(page.lastPoint.score) : ""
                        color: styler.themeSecondaryColor
                        font.pixelSize: styler.themeFontSizeSmall
                    }
                    LabelPL {
                        anchors.right: parent.right
                        visible: page.lastPoint !== null && page.lastPoint.hr > 0
                        text: visible ? qsTr("%1 bpm").arg(page.lastPoint.hr) : ""
                        color: styler.themeSecondaryColor
                        font.pixelSize: styler.themeFontSizeSmall
                    }
                }
            }

            Graph {
                id: graphSleepPhases
                graphHeight: 40 * nightPhases.length
                // the last phase of the night says nothing
                showLastValue: false
                showGrid: false
                rowColor: styler.surfaceColor

                axisX.mask: "h:mm"
                axisY.units: ""
                type: DataSource.SleepPhases
                graphType: bar

                // the value of a point is its row: 1 for the first phase of nightPhases, 2 for the second...
                colorMap: phaseColorMap(nightPhases)
                defaultColor: phaseColors[nightPhases[nightPhases.length - 1]]

                // a row for each phase, its name at the whole values
                barHeight: 0.8
                axisY.grid: 2 * nightPhases.length
                minY: 0.5
                maxY: nightPhases.length + 0.5
                valueConverter: function(value) {
                    if (value % 1 !== 0) {
                        return "";
                    }
                    return phaseNames[nightPhases[value - 1]];
                }
                onClicked: {
                    updateNight();
                }
            }

            // the key: a line for each stage of the night, in the colors of the charts
            Column {
                width: parent.width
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
                            text: qsTr("%1 (%2%)").arg(decimalToHourMin(modelData.hours))
                                                   .arg(Math.round(modelData.hours * 100 / page.stagesTotal))
                        }
                    }
                }
            }
        }

        ChartCard {
            title: qsTr("Sleep Summary")
            info: qsTr("Recommended %1-%2 h").arg(page.sleepRange[0]).arg(page.sleepRange[1])
            onClicked: graphSleepSummary.updateGraph(day)

            Graph {
                id: graphSleepSummary
                graphHeight: 300

                //: Format for day on the sleep summary graph, the weekday is below it
                axisX.mask: qsTr("d")
                axisY.units: qsTr("Hours")
                type: DataSource.SleepSummary
                graphType: bar
                timeSeries: false
                showAverage: true
                bandLow: page.sleepRange[0]
                bandHigh: page.sleepRange[1]
                bandColor: styler.chartRangeColor
                defaultColor: styler.chartLightSleepColor
                secondColor: styler.chartDeepSleepColor
                thirdColor: styler.chartRemSleepColor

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
    }

    function updateGraphs() {
        graphSleepSummary.updateGraph(day);
        updateNight();
    }

    // phases of the night chart from DataSource.SleepPhases: 1 deep, 2 light, 3 REM, 4 awake
    readonly property var phaseNames: ["", qsTr("Deep"), qsTr("Light"), qsTr("REM"), qsTr("Awake")]
    readonly property var phaseColors: ["", styler.chartDeepSleepColor, styler.chartLightSleepColor,
        styler.chartRemSleepColor, styler.chartAwakeColor]
    // the rows of the night chart, from the bottom: deep and light always, REM and awake only when the night has them,
    // so a watch without them gets no empty rows
    property var nightPhases: [1, 2, 3, 4]

    function updateNight() {
        var points = dataSource.data(DataSource.SleepPhases, day);
        var phases = [1, 2];
        for (var phase = 3; phase <= 4; phase++) {
            for (var i = 0; i < points.length; i++) {
                if (points[i].y === phase) {
                    phases.push(phase);
                    break;
                }
            }
        }
        for (var j = 0; j < points.length; j++) {
            points[j].y = phases.indexOf(points[j].y) + 1;
        }
        nightPhases = phases;
        graphSleepPhases.setPoints(points);
    }

    function phaseColorMap(phases) {
        var map = [];
        for (var i = 0; i < phases.length - 1; i++) {
            map.push({ "limit": i + 1, "color": phaseColors[phases[i]] });
        }
        return map;
    }

    function stageList(point) {
        var list = [];
        if (!point) {
            return list;
        }
        if (point.y > 0) {
            list.push({ "name": qsTr("Light Sleep"), "hours": point.y, "color": graphSleepSummary.defaultColor });
        }
        if (point.z > 0) {
            list.push({ "name": qsTr("Deep Sleep"), "hours": point.z, "color": graphSleepSummary.secondColor });
        }
        if (point.a > 0) {
            list.push({ "name": qsTr("REM Sleep"), "hours": point.a, "color": graphSleepSummary.thirdColor });
        }
        if (point.b > 0) {
            list.push({ "name": qsTr("Awake"), "hours": point.b, "color": styler.chartAwakeColor });
        }
        return list;
    }

    // "23:10 - 6:37": the start and end of the night of the night chart
    function sleepTimes(points) {
        if (!points || points.length === 0) {
            return "";
        }
        var start = new Date(points[0].start * 1000);
        var end = new Date(points[points.length - 1].end * 1000);
        return Qt.formatTime(start, "h:mm") + " - " + Qt.formatTime(end, "h:mm");
    }

    function recommendedSleep() {
        // the age as on the heart rate page
        var dob = AmazfishConfig.profileDOB;
        var age = Math.abs(new Date(Date.now() - dob.getTime()).getUTCFullYear() - 1970);
        if (!age || (age >= 18 && age < 65)) {
            return [7, 9]; // adults, also without a date of birth
        } else if (age < 6) {
            return [10, 13];
        } else if (age < 13) {
            return [9, 12];
        } else if (age < 18) {
            return [8, 10];
        }
        return [7, 8];
    }

    function isToday(date) {
        return date.toDateString() === new Date().toDateString();
    }

    function eveningText(date) {
        var evening = new Date(date);
        evening.setDate(date.getDate() - 1);
        return Qt.formatDate(evening, "ddd") + " " + evening.toLocaleDateString(Qt.locale(), Locale.ShortFormat);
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
