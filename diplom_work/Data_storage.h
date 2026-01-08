#pragma once
#include <array>
#include <map>
#include <tuple>
#include <iostream>
using namespace std;
class Data_storage
{
	struct vertex
	{               
		array<float, 3> arr_of_function_value; 
		vertex(float f_1_value, float f_2_value, float f_3_value):arr_of_function_value(f_1_value, f_2_value,f_3_value) {}
	};
	map<tuple<int, int, int>, vertex> map_of_value;
	array<tuple<int, int, int>, 36> ar_of_vertex_coordinates;
public:
	void Add_data_piece(int x, int y, int z, float  f_1_value, float  f_2_value, float  f_3_value);
	bool Get_info_from_data_piece(int x, int y, int z, float& f_1_value, float& f_2_value, float& f_3_value);
	void Fill_ar_of_vertex_coordinates();
	array<tuple<int, int, int>, 36> & Get_ar_of_vertex_coordinates();
};