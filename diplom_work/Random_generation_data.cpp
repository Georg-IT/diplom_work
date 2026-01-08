#include "Random_generation_data.h"
bool Random_generation_data()
{
    srand(time(NULL));
    ofstream Random_data;
    Random_data.open("Data.txt", ios::out);
    if (Random_data.is_open())
    {
        Random_data << float((rand() % 256) / 255.) << ' ' << float((rand() % 256) / 255.) << ' ' << float((rand() % 256) / 255.) << ' ' << 0 << ' ' << 0 << ' ' << 0;
        Random_data << endl;
        for (int i = 0;i < 5;i++)
        {
            Random_data << float((rand() % 256) / 255.) << ' ' << float((rand() % 256) / 255.) << ' ' << float((rand() % 256) / 255.) << ' ' << i << ' ' << i << ' ' << 1 + i;
            Random_data << endl;
            Random_data << float((rand() % 256) / 255.) << ' ' << float((rand() % 256) / 255.) << ' ' << float((rand() % 256) / 255.) << ' ' << i << ' ' << 1 + i << ' ' << i;
            Random_data << endl;
            Random_data << float((rand() % 256) / 255.) << ' ' << float((rand() % 256) / 255.) << ' ' << float((rand() % 256) / 255.) << ' ' << 1 + i << ' ' << i << ' ' << i;
            Random_data << endl;
            Random_data << float((rand() % 256) / 255.) << ' ' << float((rand() % 256) / 255.) << ' ' << float((rand() % 256) / 255.) << ' ' << i << ' ' << 1 + i << ' ' << 1 + i;
            Random_data << endl;
            Random_data << float((rand() % 256) / 255.) << ' ' << float((rand() % 256) / 255.) << ' ' << float((rand() % 256) / 255.) << ' ' << 1 + i << ' ' <<  i << ' ' << 1 + i;
            Random_data << endl;
            Random_data << float((rand() % 256) / 255.) << ' ' << float((rand() % 256) / 255.) << ' ' << float((rand() % 256) / 255.) << ' ' << 1 + i << ' ' << 1 + i << ' ' << i;
            Random_data << endl;
            Random_data << float((rand() % 256) / 255.) << ' ' << float((rand() % 256) / 255.) << ' ' << float((rand() % 256) / 255.) << ' ' << 1 + i << ' ' << 1 + i << ' ' << 1 + i;
            Random_data << endl;
        }
        Random_data.close();
        return true;
    }
    else
    {
        return false;
    }
}