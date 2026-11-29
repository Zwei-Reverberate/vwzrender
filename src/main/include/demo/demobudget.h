#pragma once
#include <chrono>
#include <cstdlib>
#include <string>

namespace demo
{
	inline std::chrono::seconds demoBudgetSeconds()
	{
		if (const char* text = std::getenv("VB_LOOP_SECONDS"))
		{
			const long seconds = std::strtol(text, nullptr, 10);
			if (seconds > 0)
			{
				return std::chrono::seconds(seconds);
			}
		}
		return std::chrono::seconds(0);
	}

	inline std::chrono::steady_clock::duration demoLoopBudget()
	{
		const std::chrono::seconds seconds = demoBudgetSeconds();
		if (seconds.count() > 0)
		{
			return seconds;
		}
		return std::chrono::steady_clock::duration::max();
	}

	inline std::string demoLoopBudgetText()
	{
		const std::chrono::seconds seconds = demoBudgetSeconds();
		if (seconds.count() > 0)
		{
			return "限时 " + std::to_string(seconds.count()) + " 秒";
		}
		return "ESC/X 退出";
	}
}