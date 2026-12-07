pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import SudokuSolver

Rectangle {
    id: root

    required property SudokuBackend backend

    Layout.alignment: Qt.AlignHCenter
    Layout.fillWidth: true
    Layout.maximumWidth: 550
    Layout.preferredHeight: 42

    readonly property int stepState: root.backend.stepState
    readonly property bool isActive: root.backend.isBusy && root.backend.visualize && root.backend.targetRow >= 0

    color: {
        if (!root.isActive) return "#f4f6f7";
        if (root.stepState === SudokuSolver.DeadEnd) return "#fdedec";
        if (root.stepState === SudokuSolver.Backtracking) return "#fef5e7";
        if (root.stepState === SudokuSolver.Scanning) return "#f5eef8";
        if (root.stepState === SudokuSolver.Exhausted) return "#f2f4f4";
        return "#eaf2f8";                           // Selecting / Trying
    }
    radius: 8
    border.color: {
        if (!root.isActive) return "#dce1e5";
        if (root.stepState === SudokuSolver.DeadEnd) return "#e74c3c";
        if (root.stepState === SudokuSolver.Backtracking) return "#f39c12";
        if (root.stepState === SudokuSolver.Scanning) return "#9b59b6";
        if (root.stepState === SudokuSolver.Exhausted) return "#95a5a6";
        return "#85c1e9";
    }
    border.width: 1

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        spacing: 8

        // 1. 단계 상태 배지
        Rectangle {
            visible: root.isActive
            Layout.preferredHeight: 24
            Layout.preferredWidth: badgeText.implicitWidth + 16
            radius: 4
            color: {
                if (root.stepState === SudokuSolver.Selecting)      return "#2980b9"; 
                if (root.stepState === SudokuSolver.Trying)         return "#27ae60"; 
                if (root.stepState === SudokuSolver.DeadEnd)        return "#c0392b"; 
                if (root.stepState === SudokuSolver.Backtracking)   return "#d35400"; 
                if (root.stepState === SudokuSolver.Scanning)       return "#8e44ad"; 
                if (root.stepState === SudokuSolver.Exhausted)      return "#7f8c8d";

                
                return "#7f8c8d";
            }
            Text {
                id: badgeText
                anchors.centerIn: parent
                font.pixelSize: 11
                font.bold: true
                color: "#ffffff"
                text: {
                    if (root.stepState === SudokuSolver.Selecting)      return "후보 탐색";
                    if (root.stepState === SudokuSolver.Trying)         return "대입 시도";
                    if (root.stepState === SudokuSolver.DeadEnd)        return "모순 감지!";
                    if (root.stepState === SudokuSolver.Backtracking)   return "백트래킹";
                    if (root.stepState === SudokuSolver.Scanning)       return "최소 탐색";
                    if (root.stepState === SudokuSolver.Exhausted)      return  "후보 소진";
                    return "진행 중";
                }
            }
        }

        // 타겟 셀 좌표 및 현재 액션 설명
        Text {
            Layout.fillWidth: true
            elide: Text.ElideRight
            font.pixelSize: 12
            font.bold: true
            color: {
                if (!root.isActive) return "#7f8c8d";
                if (root.stepState === SudokuSolver.DeadEnd)        return "#c0392b";
                if (root.stepState === SudokuSolver.Backtracking)   return "#d35400";
                if (root.stepState === SudokuSolver.Scanning)       return "#6c3483";
                if (root.stepState === SudokuSolver.Exhausted)      return "#566573";
                return "#2c3e50";
            }
            text: {
                if (!root.isActive) {
                    if (root.backend.statusMessage !== "")
                        return root.backend.statusMessage;
                    if (!root.backend.visualize) {
                        return root.backend.isBusy
                            ? "고속 풀이 진행 중 (Visualize 꺼짐)"
                            : "Visualize 꺼짐 (Visualize를 켜면 탐색 과정이 표시됩니다)";
                    }
                    return "Visualize 대기 중 (풀이 시작 시 탐색 과정이 표시됩니다)"
                }

                const r = root.backend.targetRow + 1;
                const c = root.backend.targetCol + 1;
                if (root.stepState === SudokuSolver.Selecting)    return `Cell (${r}, ${c}) 최소 후보 (${root.backend.targetCandidates.length}개) 선택`;
                if (root.stepState === SudokuSolver.Trying)       return `Cell (${r}, ${c}) ⟵ '${root.backend.tryingValue}'대입`;
                if (root.stepState === SudokuSolver.DeadEnd)      return `Cell (${r}, ${c}) 가능한 후보 없음! (되돌아감)`;
                if (root.stepState === SudokuSolver.Backtracking) return `Cell (${r}, ${c}) ✕ '${root.backend.tryingValue}'실패 (백트래킹)`;
                if (root.stepState === SudokuSolver.Scanning)     return `Cell (${r}, ${c}) 최소 후보 갱신`;
                if (root.stepState === SudokuSolver.Exhausted)    return `Cell (${r}, ${c}) 모든 후보 실패 (상위 복귀)`;
                return root.backend.statusMessage;
            }
        }

        // 3. 고정 위치 1~9 후보 
        RowLayout {
            visible: root.isActive && root.backend.targetCandidates.length > 0
            spacing: 3

            Repeater {
                model: [1, 2, 3, 4, 5, 6, 7, 8, 9]
                Rectangle {
                    id: chip
                    required property int modelData
                    readonly property bool isCand: root.backend.targetCandidates.indexOf(modelData) !== -1
                    readonly property bool isCurrent: root.backend.tryingValue === modelData

                    Layout.preferredHeight: 22
                    Layout.preferredWidth: 18
                    radius: 4
                    color: {
                        if (isCurrent) return (root.stepState === SudokuSolver.Backtracking) ? "#e74c3c" : "#2980b9";
                        if (isCand) return "#ffffff";
                        return "transparent";
                    }
                    border.color: isCurrent ? "transparent" : (isCand ? "#85c1e9" : "#dce1e5")
                    border.width: isCand ? 1 : 0.5
                    opacity: isCand ? 1.0 : 0.25

                    Text {
                        anchors.centerIn: parent
                        text: chip.modelData.toString()
                        font.pixelSize: 11
                        font.bold: chip.isCurrent || chip.isCand
                        color: chip.isCurrent ? "#ffffff" : (chip.isCand ? "#1f618d" : "#95a5a6")
                    }
                }
            }
        }
    }
}
