#pragma once
#include <demo/demobase.h>

namespace demo
{
	class Demo8 : public DemoBase<Demo8>
	{
	private:
		void runVkTriangle();

	public:
		void runImpl();
	};
}
