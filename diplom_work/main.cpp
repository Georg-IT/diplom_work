#include <iostream>
#include "Random_generation_data.h"
#include "First.h"
using namespace std;
int main()
{
	std::setlocale(LC_ALL, "ru");
	if (Random_generation_data())
	{
<<<<<<< HEAD
		cout << "Данные созданы и записаны" << endl;
=======
		cout << "Nice" << endl;
>>>>>>> 0fb10e62d4914696deaae8cb389c8580913234a5
		First();
	}
	else
	{
		cout << "Proplem with txt file" << endl;
	}
	return 0;
}