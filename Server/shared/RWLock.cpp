#include "stdafx.h"
#include "RWLock.h"

RWLock::RWLock()
	: m_readers(0), m_writers(0), m_writing(false)
{
}

void RWLock::AcquireReadLock()
{
	std::unique_lock<std::mutex> lock(m_mutex);

	// Writer preference: a waiting writer blocks new readers, so it cannot starve.
	m_condition.wait(lock, [this] { return !m_writing && m_writers == 0; });
	++m_readers;
}

void RWLock::ReleaseReadLock()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	if (m_readers > 0)
		--m_readers;

	if (m_readers == 0 && m_writers != 0)
		m_condition.notify_all();
}

void RWLock::AcquireWriteLock()
{
	std::unique_lock<std::mutex> lock(m_mutex);
	++m_writers;
	m_condition.wait(lock, [this] { return !m_writing && m_readers == 0; });
	m_writing = true;
}

void RWLock::ReleaseWriteLock()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_writing = false;
	if (m_writers > 0)
		--m_writers;

	m_condition.notify_all();
}
