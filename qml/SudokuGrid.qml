pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import SudokuSolver

Rectangle {
    id: grid

    required property SudokuBackend backend

    // 현재 포커스 대상 인덱스
    property int focusedIndex: -1

    Layout.alignment: Qt.AlignHCenter
    implicitWidth: gridLayout.implicitWidth
    implicitHeight: gridLayout.implicitHeight
    color: "#34495e" // 3x3 블록 간격 (3px)을 통해 자연스럽게 구분선으로 표시됨


    // 작업 중일 때 그리드 조작 방지
    enabled: !backend.isBusy

    // 포커스 셀 상태값 갱신
    function focusCellAt(targetIndex) {
        focusedIndex = targetIndex;
    }

    GridLayout {
        id: gridLayout
        anchors.fill: parent
        columns: 9
        rowSpacing: 0
        columnSpacing: 0

        Repeater {
            id: cellRepeater
            objectName: "cellRepeater"
            model: grid.backend
            delegate: SudokuCell {
                backend: grid.backend
                parentGrid: grid
            }
        }
    }
}
