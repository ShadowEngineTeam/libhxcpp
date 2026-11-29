// Emscripten's single-threaded pthread functions, which it leaves out of Wasm Workers builds

#include <pthread.h>
#include <errno.h>
#include <stdlib.h>
#include <emscripten/emscripten.h>

#ifndef PTHREAD_KEYS_MAX
#define PTHREAD_KEYS_MAX 128
#endif

extern "C"
{

int pthread_mutexattr_init(pthread_mutexattr_t *attr) { return 0; }
int pthread_mutexattr_destroy(pthread_mutexattr_t *attr) { return 0; }
int pthread_mutexattr_settype(pthread_mutexattr_t *attr, int type) { return 0; }

int pthread_mutex_init(pthread_mutex_t *__restrict mutex, const pthread_mutexattr_t *__restrict attr) { return 0; }
int pthread_mutex_destroy(pthread_mutex_t *mutex) { return 0; }
int pthread_mutex_lock(pthread_mutex_t *mutex) { return 0; }
int pthread_mutex_trylock(pthread_mutex_t *mutex) { return 0; }
int pthread_mutex_unlock(pthread_mutex_t *mutex) { return 0; }

int pthread_condattr_init(pthread_condattr_t *attr) { return 0; }
int pthread_condattr_destroy(pthread_condattr_t *attr) { return 0; }
int pthread_condattr_setclock(pthread_condattr_t *attr, clockid_t clock) { return 0; }

int pthread_cond_init(pthread_cond_t *__restrict cond, const pthread_condattr_t *__restrict attr) { return 0; }
int pthread_cond_destroy(pthread_cond_t *cond) { return 0; }
int pthread_cond_wait(pthread_cond_t *__restrict cond, pthread_mutex_t *__restrict mutex) { return 0; }
int pthread_cond_signal(pthread_cond_t *cond) { return 0; }
int pthread_cond_broadcast(pthread_cond_t *cond) { return 0; }

int pthread_rwlock_rdlock(pthread_rwlock_t *rwlock) { return 0; }
int pthread_rwlock_wrlock(pthread_rwlock_t *rwlock) { return 0; }
int pthread_rwlock_unlock(pthread_rwlock_t *rwlock) { return 0; }

static void *sKeyValues[PTHREAD_KEYS_MAX];
static bool sKeyUsed[PTHREAD_KEYS_MAX];

int pthread_key_create(pthread_key_t *key, void (*destructor)(void *))
{
	for (int i = 0; i < PTHREAD_KEYS_MAX; i++)
	{
		if (!sKeyUsed[i])
		{
			sKeyUsed[i] = true;
			sKeyValues[i] = nullptr;
			*key = (pthread_key_t)i;
			return 0;
		}
	}

	return EAGAIN;
}

void *pthread_getspecific(pthread_key_t key)
{
	return (unsigned)key < PTHREAD_KEYS_MAX ? sKeyValues[key] : nullptr;
}

int pthread_setspecific(pthread_key_t key, const void *value)
{
	if ((unsigned)key >= PTHREAD_KEYS_MAX || !sKeyUsed[key])
		return EINVAL;

	sKeyValues[key] = (void *)value;
	return 0;
}

static int sMainThread;

pthread_t pthread_self(void)
{
	return (pthread_t)&sMainThread;
}

int pthread_detach(pthread_t thread) { return 0; }

void emscripten_thread_sleep(double msecs)
{
	double target = emscripten_get_now() + msecs;
	while (emscripten_get_now() < target)
	{
	}
}

}
