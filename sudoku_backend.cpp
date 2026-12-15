#include "sudoku_backend.h"

#include "sudoku_solver.h"

#include <QCoreApplication>
#include <QThread>
#include <bitset>
#include <cstddef>

namespace {
    QVariantList toVariantList(const QVector<int>& nums)
    {
        QVariantList list;
        list.reserve(nums.size());
        for (int num : nums)
            list.append(num);
        return list;
    }
} // namespace

SudokuBackend::SudokuBackend(QObject *parent)
    : QAbstractListModel{parent}
{
    // ====================================================
    // 스레드 간 안전한 시그널 전송을 위한 Qt 메타타입 등록
    // ====================================================
    qRegisterMetaType<std::expected<int, SolveResult>>("std::expected<int, SolveResult>");
    qRegisterMetaType<SolverWorker::JobType>("SolverWorker::JobType");
    qRegisterMetaType<StepInfo>("StepInfo");
    qRegisterMetaType<StepState>("StepState");
}

SudokuBackend::~SudokuBackend()
{
    stop(); // 종료 시 스레드 정리
    if(m_workerThread) {
        m_workerThread->quit();
        m_workerThread->wait();
    }
}

int SudokuBackend::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    
    return 81;
}

QVariant SudokuBackend::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return QVariant();
    
    int idx = index.row();
    if (idx < 0 || idx >= 81)
        return QVariant();

    if (role == Qt::DisplayRole || role == ValueRole) {
        return m_boardState.value(idx);
    } else if (role == ErrorRole) {
        return m_boardState.isError(idx);
    } else if (role == IsTargetRole) {
        return (idx == m_targetIndex);
    } else if (role == CandidatesRole) {
        // 타겟 셀은 대입/백트래킹 중에도 기존 후보 목록을 배경에 유지함
        if (idx == m_targetIndex && !m_targetCandidates.isEmpty()) {
            return toVariantList(m_targetCandidates);
        }

        // 해당 빈 셀에 들어갈 수 있는 1~9 유효 후보 숫자를 즉시 계산
        QVariantList candidateList;
        if (m_boardState.value(idx) == 0) {
            const auto& bits = m_boardState.candidatesMask(idx);
            for (int num = 1; num <= 9; ++num) {
                if (bits.test(num - 1)) {
                    candidateList.append(num);
                }
            }
        }
        return candidateList;
    } else if (role == IsGivenRole) {
        return m_boardState.isGiven(idx);
    } else if (role == StepStateRole) {
        return (idx == m_targetIndex) ? static_cast<int>(m_stepState) : static_cast<int>(StepState::None);
    } else if (role == TryingValueRole) {
        return (idx == m_targetIndex) ? m_tryingValue : 0;
    }

    return QVariant();
}

QHash<int, QByteArray> SudokuBackend::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[ValueRole] = "value";
    roles[ErrorRole] = "isError";
    roles[CandidatesRole] = "candidates";
    roles[IsTargetRole] = "isTarget";
    roles[IsGivenRole] = "isGiven";
    roles[StepStateRole] = "stepState";
    roles[TryingValueRole] = "tryingValue";
    return roles;
}

void SudokuBackend::setVisualize(bool v)
{
    if(m_visualize != v) {
        m_visualize = v;
        emit visualizeChanged();
    }
}

void SudokuBackend::setShowCandidates(bool v)
{
    if (m_showCandidates != v) {
        m_showCandidates = v;
        emit showCandidatesChanged();
    }
}

void SudokuBackend::setShowMrvHeatmap(bool v)
{
    if (m_showMrvHeatmap != v) {
        m_showMrvHeatmap = v;
        emit showMrvHeatmapChanged();
    }
}

void SudokuBackend::setShowMrvScan(bool v)
{
    if (m_showMrvScan != v) {
        m_showMrvScan = v;
        emit showMrvScanChanged();
    }
}

void SudokuBackend::setDelay(int d)
{
    if(m_delay != d) {
        m_delay = d;
        emit delayChanged();
    }
}

void SudokuBackend::setAlgorithm(SudokuSolver::SolveAlgorithm algo)
{
    if (m_algorithm != algo) {
        m_algorithm = algo;
        emit algorithmChanged();
    }
}

QVariantList SudokuBackend::targetCandidates() const
{
    return toVariantList(m_targetCandidates);
}

void SudokuBackend::setCell(int cellIndex, int value)
{
    if(m_isBusy) return; // 작업 중엔 수정 불가

    const auto result = m_boardState.setCell(cellIndex, value);
    if (!result.valueChanged) return;

    // 1. 자기 자신: 값, 후보, 초기 숫자 역할 갱신
    QModelIndex selfIdx = index(cellIndex, 0);
    emit dataChanged(selfIdx, selfIdx, {ValueRole, CandidatesRole, IsGivenRole});

    // 2. 20개 피어 셀 중 빈 칸인 셀에 대해서만 CandidatesRole 정밀 타겟팅 방출
    for (int idx{0}; idx < 81; ++idx) {
        if (idx != cellIndex && result.affectedPeers.test(static_cast<size_t>(idx))) {
            if (m_boardState.value(idx) == 0) {
                QModelIndex peerIdx = index(idx, 0);
                emit dataChanged(peerIdx, peerIdx, {CandidatesRole});
            }
        }
    }

    // 3. 값이 바뀔 때마다 에러 상태 갱신
    checkErrors();
}

void SudokuBackend::clear()
{
    if(m_isBusy) return; // 작업 중엔 수정 불가

    // 전체 보드가 지워질 때는 모델 리셋으로 뷰를 원자적으로 동기화
    beginResetModel();
    const bool wasErrors{m_boardState.clear()};
    const bool hadStepState{resetStepState()};
    const bool hadStatusMessage{!m_statusMessage.isEmpty()};
    m_statusMessage.clear();
    endResetModel();

    // 상태가 실제로 변경되었을 때만 프로퍼티 신호 방출
    if (wasErrors) {
        emit hasErrorsChanged();
    }
    if (hadStepState) {
        emit stepInfoChanged();
    }
    if (hadStatusMessage) {
        emit statusMessageChanged();
    }
}

bool SudokuBackend::isValidBoard() const
{
    return m_boardState.isValidBoard();
}

// --- 메인 기능 ---
void SudokuBackend::startWorker(SolverWorker::JobType jobType, int difficulty)
{
    if (m_worker) {
        m_worker->requestStop();
    }
    if (m_workerThread && m_workerThread->isRunning()) {
        m_workerThread->quit();
        m_workerThread->wait();
    }

    m_isBusy = true;
    emit isBusyChanged();

    m_workerThread = new QThread;

    // JobType에 따라 인자가 다르지만, SolverWorker 생성자 활용
    bool visualize = (jobType == SolverWorker::JobType::Solve) ? m_visualize : false;
    int delay = (jobType == SolverWorker::JobType::Solve) ? m_delay : 0;
    bool showMrvScan = (jobType == SolverWorker::JobType::Solve && visualize) ? m_showMrvScan : false;

    // Worker 생성 (Solve 모드)
    m_worker = new SolverWorker(m_boardState.board(), jobType, visualize, delay, difficulty, m_algorithm, showMrvScan);
    m_worker->moveToThread(m_workerThread);

    // 시그널 연결
    connect(m_workerThread, &QThread::started, m_worker, &SolverWorker::process);
    connect(m_worker, &SolverWorker::stepUpdated, this, &SudokuBackend::handleStepUpdate);
    connect(m_worker, &SolverWorker::finished, this, &SudokuBackend::handleWorkerFinished);

    // 자동 정리 연결
    connect(m_worker, &SolverWorker::finished, m_workerThread, &QThread::quit);
    connect(m_worker, &SolverWorker::finished, m_worker, &SolverWorker::deleteLater);
    connect(m_workerThread, &QThread::finished, m_workerThread, &QThread::deleteLater);

    // 스레드 종료 시 멤버 포인터 초기화는 handleWorkerFinished에서 수행하는 게 안전
    m_workerThread->start();
}

void SudokuBackend::solve()
{
    if(m_isBusy) return;
    if(!isValidBoard()) {
        emit solveFinished(1, 0); // 실패 상태코드 1, 시간 0ms 통보
        return;
    }

    // 풀이 시작 시점의 보드 숫자를 초기 문제(Given)로 확정
    m_boardState.syncGivenCellsFromBoard();
    emit dataChanged(index(0, 0), index(80, 0), {IsGivenRole});
    startWorker(SolverWorker::JobType::Solve);
}

void SudokuBackend::generatePuzzle(int difficulty)
{
    if(m_isBusy) return;

    startWorker(SolverWorker::JobType::Generate, difficulty);
}

void SudokuBackend::stop()
{
    if(m_worker && m_isBusy) {
        m_worker->requestStop();
        // 스레드가 종료될 때까지 기다리지 않음
        // 종료되면 handleWorkerFinished가 호출됨.
    }
}

void SudokuBackend::togglePause()
{
    if(!m_worker || !m_isBusy) return;

    m_isPaused = !m_isPaused; // 상태 반전

    // 워커의 멤버 함수를 메인 스레드에서 직접 호출
    // setPaused() 내부는 QMutexLocker에 의해 보호되며,
    // 일시정지 해제 시 wakeAll()로 블로킹 중인 워커 스레드를 즉시 깨워야 하므로
    // QueuedConnection이 아닌 직접 호출이 의도적으로 필요함.
    m_worker->setPaused(m_isPaused);

    emit isPausedChanged();
}

// -- handler ---
void SudokuBackend::handleWorkerFinished(SolverWorker::JobType jobType, std::expected<int, SolveResult> result)
{
    m_isBusy = false;
    m_isPaused = false;
    resetStepState();
    m_statusMessage.clear();
    emit isBusyChanged();
    emit isPausedChanged();
    emit statusMessageChanged();
    emit stepInfoChanged();

    // 최종 상태 캐시 동기화 및 뷰 전체 갱신
    m_boardState.recalculateAllCandidates();
    if (jobType == SolverWorker::JobType::Generate && result.has_value()) {
        m_boardState.syncGivenCellsFromBoard();
    }

    // 전체 역할 갱신 (IsTargetRole, StepStateRole 등 포함)
    emit dataChanged(index(0, 0), index(80, 0));

    m_worker = nullptr;
    m_workerThread = nullptr; // deleteLater로 삭제되므로 포인터만 null 처리

    checkErrors(); // 최종 상태 에러 검사

    if (jobType == SolverWorker::JobType::Solve) {
        if (result.has_value()) {
            emit solveFinished(0, result.value()); // 성공(0) 및 측정 시간 전달
        } else {
            emit solveFinished(static_cast<int>(result.error()), 0); // 실패 코드(1 or 2) 및 0ms 전달
        }
    } else if (jobType == SolverWorker::JobType::Generate) {
        emit generateFinished(result.has_value());
    }
}

void SudokuBackend::handleStepUpdate(const StepInfo& info)
{
    // 1. 타겟 인덱스 및 MRV 상대 텍스트 동기화
    m_targetIndex = (info.targetRow >= 0 && info.targetCol >= 0)
                    ? (info.targetRow * 9 + info.targetCol)
                    : -1;
    m_stepState = (m_targetIndex >= 0) ? info.state : StepState::None;
    m_tryingValue = (m_targetIndex >= 0) ? info.tryingValue : 0;

    if (m_targetIndex >= 0) {
        if (!info.candidates.isEmpty() || info.state == StepState::DeadEnd || info.state == StepState::Exhausted) {
            m_targetCandidates = info.candidates;
        } else {
            m_targetCandidates = SudokuSolver::getCandidates(info.board, info.targetRow, info.targetCol, true);
        }
    } else {
        m_targetCandidates.clear();
    }
    
    // 2. 메시지 생성 및 반영
    QString newMsg;
    if (!info.extraMessage.isEmpty()) {
        newMsg = info.extraMessage;  
    } else if (info.targetRow >= 0 && info.targetCol >= 0 && !info.candidates.isEmpty()) {
        // 원시 데이터(행/열/후보)를 바탕으로 UI 문자열 가공
        QStringList strList;
        for (int num : info.candidates)
            strList << QString::number(num);
        newMsg = QString("Cell (%1, %2) ➔ Candidates: [%3]")
            .arg(info.targetRow + 1)
            .arg(info.targetCol + 1)
            .arg(strList.join(", "));
    }

    if (m_statusMessage != newMsg) {
        m_statusMessage = newMsg;
        emit statusMessageChanged();
    }
    emit stepInfoChanged();

    // 3. 보드 데이터 비교 및 20여 개 주변 셀 캐시 갱신
    m_boardState.applyBoardSnapshot(info.board, m_visualize);

    // 4. 보드 숫자, 연필 자국, 타겟 하이라이트를 동시 갱신
    emit dataChanged(index(0, 0), index(80, 0), 
    {ValueRole, CandidatesRole, IsTargetRole, StepStateRole, TryingValueRole});
}

//  --- private ---
void SudokuBackend::checkErrors()
{
    const auto result = m_boardState.recalculateErrors();
    
    if (result.hasErrorsToggled) {
        emit hasErrorsChanged();
    }

    if (result.changedCells.any()) {
        for (size_t idx{0}; idx < 81; ++idx) {
            if (result.changedCells.test(idx)) {
                QModelIndex modelIdx = index(static_cast<int>(idx), 0);
                emit dataChanged(modelIdx, modelIdx, {ErrorRole});
            }
        }
    }
}

bool SudokuBackend::resetStepState()
{
    const bool hadStepState{
        m_targetIndex != -1
        || m_stepState != StepState::None
        || m_tryingValue != 0
        || !m_targetCandidates.isEmpty()   
    };

    m_targetIndex = -1;
    m_stepState = StepState::None;
    m_tryingValue = 0;
    m_targetCandidates.clear();

    return hadStepState;
}