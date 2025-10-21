#include <iostream>

#include "./include/thread_pool.h"

// cd至build文件夹，执行”cmake --build .“即可生成新的执行文件
int main()
{ 
    using namespace thread_pool;

    ThreadPool pool(5);
    pool.start();

    pool.CommitTask([]() {
        std::cout << "Hello world1" << std::endl;
    });

    pool.CommitTask([]() {
        std::cout << "Hello world2" << std::endl;
    });

    pool.CommitTask([]() {
        std::cout << "Hello world3" << std::endl;
    });

    auto future = pool.CommitTaskWithRet([]() {
        return 3;
    });
    std::cout << future->get() << std::endl;

    return 0;
}
