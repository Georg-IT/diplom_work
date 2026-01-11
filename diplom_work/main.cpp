#include <iostream>
#include "Random_generation_data.h"
#include "First.h"
using namespace std;
int main()
{
	std::setlocale(LC_ALL, "ru");
	if (Random_generation_data())
	{
		cout << "Äàííûå ñîçäàíû è çàïèñàíû" << endl;
		First();
	}
	else
	{
		cout << "Proplem with txt file" << endl;
	}
	return 0;
}
