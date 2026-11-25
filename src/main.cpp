#include "main.hpp"

#include <exception>
#include <iostream>

int main()
{
   try
   {
      orbital::Application app;
      app.run();

      return 0;
   } catch (const std::exception &e)
   {
      std::cerr << "Fatal error: " << e.what() << '\n';

      return 1;
   }
}
