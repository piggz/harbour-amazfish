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


        ChartCard {
            title: qsTr("Heartrate")
            visible: supportsFeatureRefresh(Amazfish.TYPE_HEART_RATE)
            onClicked: graphHeartrate.updateGraph(day)

            Graph {
                id: graphHeartrate
                graphHeight: 300
                defaultColor: styler.chartHeartRateColor

                axisY.units: qsTr("BPM")
                type: DataSource.Heartrate

                minY: 0
                maxY: 200
                valueConverter: function(value) {
                    return value.toFixed(0);
                }
                onClicked: {
                    updateGraph(day);
                }
            }
        }
        ChartCard {
            title: qsTr("Steps")
            onClicked: graphSteps.updateGraph(day)

            Graph {
                id: graphSteps
                graphHeight: 300
                defaultColor: styler.chartActiveColor

                axisY.units: qsTr("Steps")
                type: DataSource.Steps

                minY: 0
                maxY: 200
                valueConverter: function(value) {
                    return value.toFixed(0);
                }
                onClicked: {
                    updateGraph(day);
                }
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

                minY: -20
                maxY: 50

                onClicked: {
                    updateGraph(day);
                }
            }
        }

    }

    function updateGraphs() {
        graphHeartrate.updateGraph(day);
        graphSteps.updateGraph(day);
        graphIntensity.updateGraph(day);
        graphHRV.updateGraph(day);
        graphBodyTemperature.updateGraph(day);
    }

    Component.onCompleted: {
        day = new Date();
    }
}
