#pragma once
#include <demo/demobase.h>

namespace demo
{
	class Demo7 : public DemoBase<Demo7>
	{
	private:
		void runVkPresent();

	public:
		void runImpl();
	};
}