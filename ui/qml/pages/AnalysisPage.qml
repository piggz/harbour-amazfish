import QtQuick 2.0
import uk.co.piggz.amazfish 1.0
import "../components"
import "../components/platform"

PagePL {
    id: page
    title: qsTr("Analysis")
    property alias day: nav.day

    pageMenu: PageMenuPL {
        PageMenuItemPL {
            iconSource: styler.iconDownloadData !== undefined ? styler.iconDownloadData : ""
            text: qsTr("Download All Data")
            onClicked: DaemonInterfaceInstance.fetchData(Amazfish.TYPE_HRV | Amazfish.TYPE_TEMPERATURE | Amazfish.TYPE_ACTIVITY);
        }
    }

    // Place our content in a Column.  The PageHeader is always placed at the top
    // of the page, followed by our content.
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
                updateGraphs();
            }
        }


        // the heart rate line over bars of the activity and sleep
        ChartCard {
            title: qsTr("Activity")
            info: graphHeartrate.average > 0 ? qsTr("Avg. %1 BPM").arg(Math.round(graphHeartrate.average)) : ""
            onClicked: updateActivity()

            Graph {
                id: graphHeartrate
                graphHeight: 300
                defaultColor: showHeartrate ? styler.chartHeartRateColor : "transparent"

                axisY.units: qsTr("BPM")
                type: DataSource.Heartrate

                minY: 0
                maxY: 200
                valueConverter: function(value) {
                    return value.toFixed(0);
                }
                onClicked: {
                    updateActivity();
                }
            }

            ChartKey {
                items: [
                    { "color": styler.chartDeepSleepColor, "label": qsTr("Deep sleep") },
                    { "color": styler.chartLightSleepColor, "label": qsTr("Light sleep") },
                    { "color": styler.chartActiveColor, "label": qsTr("Active") },
                    { "color": styler.chartInactiveColor, "label": qsTr("Inactive") }
                ].concat(showHeartrate ? [{ "color": styler.chartHeartRateColor, "label": qsTr("Heartrate"),
                                             "line": true }] : [])
            }
        }
        ChartCard {
            title: qsTr("Intensity")
            onClicked: graphIntensity.updateGraph(day)

            Graph {
                id: graphIntensity
                graphHeight: 300
                defaultColor: styler.chartIntensityColor

                axisY.units: "%"
                type: DataSource.Intensity

                minY: 0
                maxY: 100
                valueConverter: function(value) {
                    return value.toFixed(0);
                }
                onClicked: {
                    updateGraph(day);
                }
            }
        }
        ChartCard {
            title: qsTr("HRV")
            visible: supportsDataRefresh(Amazfish.TYPE_HRV)
            onClicked: graphHRV.updateGraph(day)

            Graph {
                id: graphHRV
                graphHeight: 300
                defaultColor: styler.chartHrvColor

                axisY.units: ""
                type: DataSource.HRV

                minY: 0
                maxY: 100

                onClicked: {
                    updateGraph(day);
                }
            }
        }

        ChartCard {
            title: qsTr("Body Temperature")
            visible: supportsDataRefresh(Amazfish.TYPE_TEMPERATURE)
            onClicked: graphBodyTemperature.updateGraph(day)

            Graph {
                id: graphBodyTemperature
                graphHeight: 300
                defaultColor: styler.chartTemperatureColor

                axisY.units: "°C"
                axisX.mask: "hh:mm"

                type: DataSource.BodyTemperature
                graphType: line
                autoRange: true
                valueConverter: function(value) {
                    return value.toFixed(1);
                }

                onClicked: {
                    updateGraph(day);
                }
            }
        }

    }

    readonly property bool showHeartrate: supportsFeatureRefresh(Amazfish.TYPE_HEART_RATE)

    // the bars behind the heart rate: sleep at a fixed height, else as high as the intensity
    function updateActivity() {
        var slots = dataSource.data(DataSource.Activity, day);
        var bars = [];
        for (var i = 0; i < slots.length; i++) {
            var bar = { "x": slots[i].x, "y": Math.max(0.03, slots[i].i / 100), "c": styler.chartInactiveColor };
            if (slots[i].k === 3) {
                bar.y = 0.45;
                bar.c = styler.chartDeepSleepColor;
            } else if (slots[i].k === 2) {
                bar.y = 0.3;
                bar.c = styler.chartLightSleepColor;
            } else if (slots[i].k === 1) {
                bar.y = Math.max(0.06, slots[i].i / 100);
                bar.c = styler.chartActiveColor;
            }
            bars.push(bar);
        }
        graphHeartrate.backgroundPoints = bars;
        graphHeartrate.updateGraph(day);
    }

    function updateGraphs() {
        updateActivity();
        graphIntensity.updateGraph(day);
        graphHRV.updateGraph(day);
        graphBodyTemperature.updateGraph(day);
    }

    Component.onCompleted: {
        day = new Date();
    }
}
