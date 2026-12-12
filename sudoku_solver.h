#ifndef SUDOKU_SOLVER_H
#define SUDOKU_SOLVER_H

#include <QVector>
#include <functional>
#include <random>
#include <atomic>
#include <QObject>
#include <QtQml/qqmlregistration.h>

// 성공 실패, 사용자에 의한 중단을 구분하기 위한 리턴 타입 정의
enum class SolveResult {
    Success,
    Failed,
    Aborted
};

struct StepInfo;
using StepCallback = std::function<bool(const StepInfo& info)>;

class SudokuSolver
{
    Q_GADGET

public:
    enum class SolveAlgorithm {
        BackTracking,
        Randomly,
        MRV, // Minimum Remaining Values 휴리스틱
    };
    Q_ENUM(SolveAlgorithm)

    // 시각화 단계 상태 정의 (QML에서 SudokuSolver.DeadEnd 등으로 접근)
    enum class StepState {
        None = 0,
        Selecting,      // 타겟 셀 선정 완료
        Trying,         // 후보 숫자 대입 시도 중
        DeadEnd,        // 넣을 수 있는 후보가 없음 (모순/막다른 길 감지)
        Backtracking,   // 하위 탐색 실패로 인해 대입했던 값을 취소하고 되돌아감
        Scanning,       // MRV 최소 후보 셀 갱신 시점 탐색 표시
        Exhausted       // 셀의 모든 유효 후보를 시도했으나 전부 실패하여 상위 복귀
    };
    Q_ENUM(StepState)

    explicit SudokuSolver();

    // 유효성 검사
    static bool isValid(const QVector<QVector<int>> &board, int r, int c, int num, bool ignoreSelf = false);
    static QVector<int> getCandidates(const QVector<QVector<int>> &board, int r, int c, bool ignoreSelf = false);    

    // 백트래킹 풀이
    // callback이 nullptr이면 일반 실행, 있으면 매 단계 호출
    SolveResult solve(QVector<QVector<int>> &board,
        SolveAlgorithm algorithm = SolveAlgorithm::BackTracking,
        StepCallback callback = nullptr,
        bool showMrvScan = false,
        const std::atomic_bool* stopFlag = nullptr
    );

    // 퍼즐 생성
    bool generate(QVector<QVector<int>> &board, int difficulty,
        StepCallback callback = nullptr,
        const std::atomic_bool* stopFlag = nullptr);

    // 유일해 검증 함수
    bool hasUniqueSolution(QVector<QVector<int>>& board);

private:
    SolveResult solveBacktracking(QVector<QVector<int>> &board, StepCallback callback, const std::atomic_bool* stopFlag, int idx = 0);

    SolveResult solveRandomly(QVector<QVector<int>> &board, StepCallback callback, const std::atomic_bool* stopFlag, int idx = 0);

    SolveResult solveMRV(QVector<QVector<int>>& board, StepCallback callback = nullptr, bool showMrvScan = false, const std::atomic_bool* stopFlag = nullptr);

    // 해의 개수를 세기 위한 재귀 백트래킹 함수 (최대 2개까지만 카운트)
    int countSolutions(QVector<QVector<int>>& board, int maxCount, int idx = 0);

    static std::mt19937& get_thread_local_generator();
};

using StepState = SudokuSolver::StepState;

// =======================================================================
// StepInfo: 탐색 단계 상태 전달 및 스레드 간 비동기 전송을 위한 통합 데이터 객체
//
// - QVector의 암시적 공유(Copy-on-Write)를 지원하여 값 복사 비용이 O(1)으로 가벼움.
// - Q_DECLARE_METATYPE 등록을 통해 스레드 간 큐 전송(QueuedConnection) 및 보관이 안전함.
// =======================================================================
struct StepInfo {
    QVector<QVector<int>> board{};      // 필수: 현재 9x9 보드 상태
    int targetRow{-1};                  // 현재 주목 중인 행
    int targetCol{-1};                  // 현재 주목 중인 열
    QVector<int> candidates{};          // MRV 등 후보 숫자 목록
    StepState state{StepState::None};   // 현재 단계 상태
    int tryingValue{0};                 // 시도 중이거나 백트래킹 중인 숫자
    QString extraMessage{};             // 현재 사용하지 않음
};
Q_DECLARE_METATYPE(StepInfo)

// [Qt 6 공식 QML Enum 네임스페이스 등록 구조체]
// SudokuSolver 클래스를 건드리지 않고 QML에서 'SudokuSolver.MRV'로 안전하게 등록함
namespace QmlSudokuSolverNamespace
{
    Q_NAMESPACE
    QML_FOREIGN_NAMESPACE(SudokuSolver)
    QML_NAMED_ELEMENT(SudokuSolver)
}

#endif // SUDOKU_SOLVER_H
