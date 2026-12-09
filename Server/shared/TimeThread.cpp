#include "stdafx.h"
#include <time.h>
#include "TimeThread.h"

time_t UNIXTIME; // update this routinely to avoid the expensive time() syscall!
tm g_localTime;

static Thread s_timeThread;
static std::atomic<bool> g_bRunningThread(false);

void StartTimeThread()
{

	UNIXTIME = time(nullptr); // update it first, just to ensure it's set when we need to use it.
	//g_localTime = *localtime(&UNIXTIME);
	localtime_s(&g_localTime, &UNIXTIME);
	g_bRunningThread = true;
	s_timeThread.start(TimeThread);

}

void CleanupTimeThread()
{
	printf("Waiting for time thread to shutdown...");
	g_bRunningThread = false;
	s_timeThread.waitForExit();
	printf(" done.\n");
}

uint32_t THREADCALL TimeThread(void * lpParam)
{
	
	while (g_bRunningThread.load())
	{
		time_t t = time(nullptr);
		if (UNIXTIME != t)
		{
			UNIXTIME = t;
			//g_localTime = *localtime(&t);
			localtime_s(&g_localTime, &t);
		}
		#ifdef _WIN32
		sleep(1000); // might need to run it twice a second 
		#else	// to be sure it does in fact update somewhat accurately.. depends on the use cases.
		sleep(1);	
		#endif			
	}
	
	return 0;
}
