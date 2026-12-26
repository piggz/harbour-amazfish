import QtQuick 2.0
import "."

GraphData {
    id: graphData

    property int type: 0
    property alias graphType: graphData.graphType
    property alias lastValue: graphData.lastValue
    property alias lastY: graphData.lastY
    property alias lastZ: graphData.lastZ
    property alias colorMap: graphData.colorMap
    property alias defaultColor: graphData.defaultColor
    property alias data: graphData.dataPoints

    function updateGraph(day) {
        var dataPoints = dataSource.data(type, day);
        setPoints(dataPoints);
    }
}
