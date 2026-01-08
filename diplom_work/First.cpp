#include "First.h"
void First()
{
	int x, y, z, choice;
	float f_1_value,f_2_value,f_3_value;
	Data_storage D_S;
	ifstream ifs;
	ifs.open("Data.txt");
	if (ifs.is_open())
	{
		cout << "File is open correctly" << endl;
		while (ifs >> f_1_value >> f_2_value >> f_3_value >> x >> y >> z)
		{
			D_S.Add_data_piece(x, y, z, f_1_value, f_2_value, f_3_value);
		}
		cout << "Reading is successful " << endl;
		ifs.close();
	}
	D_S.Fill_ar_of_vertex_coordinates();
	cout << "Enter the method: 1 - the arithmetic mean of the criteria(The Dijkstra method)" << endl;
	cin >> choice;
	if (choice == 1)
	{
		cout << Dijkstra_method(D_S) << endl;
	}
	else
	{
		cout << "Incorrect input" << endl;
	}
}