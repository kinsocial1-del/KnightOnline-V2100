#include "stdafx.h"
#include "Condition.h"

Condition::Condition() : m_nLockCount(0), m_signaled(false)
{
}

void Condition::BeginSynchronized()
{
	m_lock.lock();
	++m_nLockCount;
}

void Condition::EndSynchronized()
{
	--m_nLockCount;
	m_lock.unlock();
}

uint32_t Condition::Wait(time_t timeout)
{
	std::unique_lock<std::mutex> lock(m_lock);
	m_condition.wait_for(lock, std::chrono::milliseconds(timeout), [this] { return m_signaled.load(); });
	m_signaled = false;
	return 0;
}

uint32_t Condition::Wait()
{
	std::unique_lock<std::mutex> lock(m_lock);

	// The flag keeps a signal that arrives before the wait from being lost.
	m_condition.wait(lock, [this] { return m_signaled.load(); });
	m_signaled = false;
	return 0;
}

void Condition::Signal()
{
	m_signaled = true;
	m_condition.notify_one();
}

void Condition::Broadcast()
{
	m_signaled = true;
	m_condition.notify_all();
}

Condition::~Condition()
{
}
