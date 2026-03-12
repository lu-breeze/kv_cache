#pragma once

#include <string>
#include <unordered_map>
#include <shared_mutex>
#include <mutex>
#include <optional>
#include <vector>
#include <functional>

/**
 * @brief 缓存分片
 * 每一个分片包含自己的 map 和自己的读写锁。
 */
class KVCacheShard
{
public:
    void set(const std::string &key, const std::string &value)
    {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        store_[key] = value;
    }

    std::optional<std::string> get(const std::string &key) const
    {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        auto it = store_.find(key);
        if (it != store_.end())
        {
            return it->second;
        }
        return std::nullopt;
    }

    int del(const std::string &key)
    {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        return store_.erase(key);
    }

    long long incr(const std::string &key)
    {
        long long new_value = 0;

        std::unique_lock<std::shared_mutex> lock(mutex_);

        auto it = store_.find(key);

        if (it == store_.end())
        {
            new_value = 1;
        }
        else
        {
            try
            {
                new_value = std::stoll(it->second) + 1;
            }
            catch (const std::exception &e)
            {
                throw std::runtime_error("value is not an integer or out of range");
            }
        }

        store_[key] = std::to_string(new_value);
        return new_value;
    }

    long long incrBy(const std::string &key, long long increment)
    {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        long long new_value = 0;
        auto it = store_.find(key);
        if (it == store_.end())
        {
            new_value = increment;
        }
        else
        {
            try
            {
                new_value = std::stoll(it->second) + increment;
            }
            catch (...)
            {
                throw std::runtime_error("value is not an integer");
            }
        }
        store_[key] = std::to_string(new_value);
        return new_value;
    }

private:
    std::unordered_map<std::string, std::string> store_;
    mutable std::shared_mutex mutex_;
};

class KVCache
{
public:
    // 分片的数量
    static const size_t SHARD_COUNT = 16;

    KVCache() : shards_(SHARD_COUNT) {}

    void set(const std::string &key, const std::string &value)
    {
        getShard(key).set(key, value);
    }

    std::optional<std::string> get(const std::string &key) const
    {
        return getShard(key).get(key);
    }

    int del(const std::string &key)
    {
        return getShard(key).del(key);
    }

    long long incr(const std::string &key)
    {
        return getShard(key).incr(key);
    }

    long long incrBy(const std::string &key, long long increment)
    {
        return getShard(key).incrBy(key, increment);
    }

private:
    KVCacheShard &getShard(const std::string &key)
    {
        size_t shardIndex = std::hash<std::string>{}(key) % SHARD_COUNT;
        return shards_[shardIndex];
    }
    const KVCacheShard &getShard(const std::string &key) const
    {
        size_t shardIndex = std::hash<std::string>{}(key) % SHARD_COUNT;
        return shards_[shardIndex];
    }

    std::vector<KVCacheShard> shards_;
};