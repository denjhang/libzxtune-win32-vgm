/**
*
* @file
*
* @brief  Async data receiver stub for win32 console
*
**/

#pragma once

//boost includes
#include <boost/shared_ptr.hpp>

namespace Async
{
  // Synchronous pass-through data receiver for console player
  template<class T>
  class DataReceiver
  {
  public:
    // For synchronous console player, just pass through to the target
    template<class Target>
    static boost::shared_ptr<Target> Create(uint_t /*threads*/, uint_t /*buffers*/, boost::shared_ptr<Target> target)
    {
      // No async buffering for console player - direct pass-through
      return target;
    }
  };
}
