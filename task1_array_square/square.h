#pragma once

// 启动数组平方 kernel：y = x * x
// d_x、d_y 为设备端指针，N 为元素个数
void squareLaunch(const float* d_x, float* d_y, int N);
