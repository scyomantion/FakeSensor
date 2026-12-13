#pragma once
#include "fslog.h"

class Process
{
private:
	string _command;
	string _environment;
	HANDLE _stdin;
	HANDLE _stdout;
	thread _thread;
	HANDLE _hProcess;
	mutex _mutex;
	condition_variable _cv;
	string _stdoutbuffer;
	bool _running;
	bool _debug;
public:
	Process(string command, string environment, bool debug);
	~Process();
	bool start();
	bool running();
	bool waitForExit(int milliseconds);
	void kill();
	void clearOutput();
	bool waitForOutput();
	bool waitForOutput(int seconds);
	bool waitForOutput(const string &data);
	bool waitForOutput(const string &data, int seconds);
	int waitForAnyOutput(const vector<string> &datas, int seconds);
	bool writeInput(const string &data);
	string output();

	template<class...Args> void debug(const string &format, Args...args)
	{
		if(!_debug)
			return;
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wformat-security"
#pragma clang diagnostic ignored "-Wformat-nonliteral"
#endif
		fs_log(format.c_str(), args...);
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
	}
private:
	void readThread();
};

