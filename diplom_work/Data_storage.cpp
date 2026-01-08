#include "Data_storage.h"
void Data_storage::Add_data_piece(int x, int y, int z, float f_1_value, float f_2_value, float f_3_value)
{
	vertex v(f_1_value, f_2_value, f_3_value);
	map_of_value.emplace(make_tuple(x,y,z),v);
}

bool Data_storage::Get_info_from_data_piece(int x, int y, int z, float& f_1_value, float& f_2_value, float& f_3_value)
{
	auto search_res = map_of_value.find(make_tuple(x, y, z));
	if (search_res != map_of_value.end())
	{
		const vertex & v = (*search_res).second;
		f_1_value = v.arr_of_function_value[0];
		f_2_value = v.arr_of_function_value[1];
		f_3_value = v.arr_of_function_value[2];
		return true;
	}
	return false;
}

void Data_storage::Fill_ar_of_vertex_coordinates()
{
	int i = 0;
	ar_of_vertex_coordinates[0] = make_tuple(0, 0, 0);
	for (int j = 0;j < 5;j++)
	{
		ar_of_vertex_coordinates.at(i + 1) = make_tuple(j, j, j+1);
		ar_of_vertex_coordinates.at(i + 2) = make_tuple(j, j+1, j);
		ar_of_vertex_coordinates.at(i + 3) = make_tuple(j+1, j, j);
		ar_of_vertex_coordinates.at(i + 4) = make_tuple(j, j+1, j+1);
		ar_of_vertex_coordinates.at(i + 5) = make_tuple(j+1, j, j+1);
		ar_of_vertex_coordinates.at(i + 6) = make_tuple(j + 1, j + 1, j);
		ar_of_vertex_coordinates.at(i + 7) = make_tuple(j + 1, j + 1, j + 1);
		i = i + 7;
	}
}

array<tuple<int, int, int>, 36> & Data_storage::Get_ar_of_vertex_coordinates()
{
	return ar_of_vertex_coordinates;
}
