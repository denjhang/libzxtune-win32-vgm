/**
*
* @file
*
* @brief  Async worker stub for win32 console
*
**/

#pragma once

//library includes
#include <error.h>
//boost includes
#include <boost/shared_ptr.hpp>
#include <boost/make_shared.hpp>

namespace Async
{
  // Worker interface for async operations
  class Worker
  {
  public:
    typedef boost::shared_ptr<Worker> Ptr;

    virtual ~Worker() {}

    virtual void Initialize() = 0;
    virtual void Finalize() = 0;
    virtual void Suspend() = 0;
    virtual void Resume() = 0;
    virtual void ExecuteCycle() = 0;
    virtual bool IsFinished() const = 0;
  };

  // Job control interface
  class Job
  {
  public:
    typedef boost::shared_ptr<Job> Ptr;

    virtual ~Job() {}

    virtual void Start() = 0;
    virtual void Pause() = 0;
    virtual void Stop() = 0;
    virtual bool IsActive() const = 0;
    virtual bool IsPaused() const = 0;
  };

  // Synchronous implementation for console player
  class SyncJob : public Job
  {
  public:
    explicit SyncJob(Worker::Ptr worker)
      : WorkerInstance(worker)
      , Active(false)
      , Paused(false)
    {
    }

    virtual void Start()
    {
      if (!Active)
      {
        WorkerInstance->Initialize();
        Active = true;
        Paused = false;

        // Execute synchronously until finished
        while (!WorkerInstance->IsFinished())
        {
          WorkerInstance->ExecuteCycle();
        }

        WorkerInstance->Finalize();
        Active = false;
      }
    }

    virtual void Pause()
    {
      if (Active && !Paused)
      {
        WorkerInstance->Suspend();
        Paused = true;
      }
    }

    virtual void Stop()
    {
      if (Active)
      {
        WorkerInstance->Finalize();
        Active = false;
        Paused = false;
      }
    }

    virtual bool IsActive() const
    {
      return Active;
    }

    virtual bool IsPaused() const
    {
      return Paused;
    }

  private:
    const Worker::Ptr WorkerInstance;
    bool Active;
    bool Paused;
  };

  inline Job::Ptr CreateJob(Worker::Ptr worker)
  {
    return boost::make_shared<SyncJob>(worker);
  }
}
