#pragma once

#include "Condition.h"
#include <condition_variable>
#include <mutex>

class RWLock
{
public: 
	RWLock();
	void AcquireReadLock();
	void ReleaseReadLock();
	void AcquireWriteLock();
	void ReleaseWriteLock();

private:
	std::mutex m_mutex;
	std::condition_variable m_condition;
	uint32_t m_readers;
	uint32_t m_writers;	// writers waiting or active
	bool m_writing;
}; 
