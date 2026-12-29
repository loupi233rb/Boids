#include "timer.h"

#include <stdio.h>
#include <stdexcept>

#if defined(WIN32)
HighPrecisionTimer::HighPrecisionTimer() {
    QueryPerformanceFrequency(&m_frequency);
    QueryPerformanceCounter(&m_startCount);
};

double HighPrecisionTimer::getElapsedSeconds() {
    LARGE_INTEGER currentCount;
    QueryPerformanceCounter(&currentCount);
    return (double)(currentCount.QuadPart - m_startCount.QuadPart) / m_frequency.QuadPart;
};

double HighPrecisionTimer::getElapsedMicroseconds() {
    LARGE_INTEGER currentCount;
    QueryPerformanceCounter(&currentCount);
    return (currentCount.QuadPart - m_startCount.QuadPart) * 1000000.0 / m_frequency.QuadPart;
};

void HighPrecisionTimer::reset() {
    QueryPerformanceCounter(&m_startCount);
};
#endif

#include <thread>

namespace {
void sleepUntil(std::chrono::steady_clock::time_point wake) {
	if (wake <= std::chrono::steady_clock::now()) return;
#if defined(_WIN32) && defined(CREATE_WAITABLE_TIMER_HIGH_RESOLUTION)
	// Windows 上普通睡眠的粒度可能超过一整个渲染帧。
	struct Timer {
		HANDLE handle = CreateWaitableTimerExW(nullptr, nullptr,
			CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_MODIFY_STATE | SYNCHRONIZE);
		~Timer() { if (handle) CloseHandle(handle); }
	};
	thread_local Timer timer;
	using ticks = std::chrono::duration<LONGLONG, std::ratio<1, 10000000>>;
	LARGE_INTEGER due;
	due.QuadPart = -std::chrono::duration_cast<ticks>(wake - std::chrono::steady_clock::now()).count();
	if (due.QuadPart >= 0) return;
	if (timer.handle && SetWaitableTimer(timer.handle, &due, 0, nullptr, nullptr, FALSE)
		&& WaitForSingleObject(timer.handle, INFINITE) == WAIT_OBJECT_0) return;
#endif
	std::this_thread::sleep_until(wake);
}
}

void FrameRateController::wait(){
	const auto deadline = last_frame_time + std::chrono::ceil<clock::duration>(target_frame_time);
	sleepUntil(deadline - std::chrono::microseconds(850));
	while (clock::now() < deadline) {}
	last_frame_time = clock::now();
	UpgrateFrameCount();
	return;
}

void FrameRateController::UpgrateFrameCount(){
	total_frame++;
	frame_count++;
	if((last_frame_time - start_count_time) >= target_output_time){
		average_fps = static_cast<double>(frame_count / std::chrono::duration_cast<std::chrono::duration<double>>(last_frame_time-start_count_time).count());
		frame_count = 0;

		// outputFps();

		start_count_time = last_frame_time;
	}
}

double FrameRateController::getFps(){return average_fps;}

void FrameRateController::outputFps(){
	printf("%.4f\n",average_fps);
	return;
}

void FrameRateController::init()
{
    this->last_frame_time = clock::now();
	this->start_count_time = clock::now();
	this->frame_count = 0;
	this->total_frame = 0;
	this->average_fps = 0.;
}

double FrameRateController::getLERP(){
	return std::chrono::duration_cast<std::chrono::duration<double>>(clock::now() - last_frame_time).count() / target_frame_time.count();
}


GTimer::GTimer(double rate, int maxstep, double fpsRfGap){
	configure(rate, maxstep, fpsRfGap);
}

void GTimer::configure(double rate, int maxstep, double fpsRfGap){
	if (!(rate >= 1.0 / duration(clock::duration::max()).count() && rate <= double(clock::period::den) / clock::period::num))
		throw std::invalid_argument("Timer rate outside clock range");
	this->deltaTime = std::chrono::round<clock::duration>(duration(1.0 / rate));
	this->maxStep = maxstep;
	this->fpsRefreshGap = duration(fpsRfGap);
	init();
}

GTimer::Rates GTimer::getRates() const {
	std::lock_guard<std::mutex> lock(ratesMutex);
	return rates;
}

void GTimer::init(){
	std::lock_guard<std::mutex> lock(ratesMutex);
	rates = {};
	this->startTime = clock::now();
	this->startCountTime = clock::now();
	this->accumulator = clock::duration::zero();
	this->totalCount = 0;
	this->stepCount = 0;
	this->curStep = 0;
}

void GTimer::addTask(const std::function<void()>& task){
	this->tasks.push_back(task);
}

void GTimer::step(){
	clock::time_point current = clock::now();
	this->accumulator += current - startTime;
	startTime = current;
	while(this->accumulator >= this->deltaTime){
		this->accumulator -= this->deltaTime;
		this->curStep++;
		for(auto &task:tasks){
			task();
		}
		stepCount++;
		if(this->curStep > this->maxStep){
			// 保留下一步已积累的时间，只跳过超过补步上限的完整周期。
			accumulator %= deltaTime;
			break;
		}
	}

	this->totalCount++;
	duration endCountTime = clock::now() - this->startCountTime;
	if(endCountTime > this->fpsRefreshGap
	   && endCountTime.count() > 0){
		std::lock_guard<std::mutex> lock(ratesMutex);
		rates = {totalCount / endCountTime.count(), stepCount / endCountTime.count()};
		this->stepCount = 0;
		this->totalCount = 0;
		this->startCountTime = clock::now();
	}

	this->curStep = 0;
	// 从本轮采样时刻算起，任务耗时计入下一轮。分段等待以便及时检查退出标志。
	const auto deadline = current + (deltaTime - accumulator);
	const auto nextCheck = clock::now() + std::chrono::milliseconds(10);
	sleepUntil(deadline < nextCheck ? deadline : nextCheck);
	return;
}

double GTimer::getLERP(){
	return static_cast<double>(accumulator.count()) / deltaTime.count();
}
