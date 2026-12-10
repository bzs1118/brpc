// Licensed to the Apache Software Foundation (ASF) under one
// or more contributor license agreements.  See the NOTICE file
// distributed with this work for additional information
// regarding copyright ownership.  The ASF licenses this file
// to you under the Apache License, Version 2.0 (the
// "License"); you may not use this file except in compliance
// with the License.  You may obtain a copy of the License at
//
//   http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing,
// software distributed under the License is distributed on an
// "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
// KIND, either express or implied.  See the License for the
// specific language governing permissions and limitations
// under the License.

#ifndef BRPC_RDMA_HELPER_H
#define BRPC_RDMA_HELPER_H

#if BRPC_WITH_RDMA

#include <infiniband/verbs.h>
#include <string>
#include <functional>
#include "bthread/types.h"


namespace brpc {
namespace rdma {

// Optional lifecycle hooks for RDMA memory regions allocated by brpc
// (both the block_pool used by dedicated RQ and SrqReceivePool used by SRQ).
// For example, GPU servers can register RDMA receive regions as CUDA
// host-pinned memory (via cudaHostRegister/cudaHostUnregister or
// cudaMallocHost/cudaFreeHost) so H2D cudaMemcpyAsync can read directly from
// zero-copy IOBuf blocks without an extra host-to-host copy.
//
// Must be configured via SetRdmaMemoryHooks() before GlobalRdmaInitializeOrDie().
struct RdmaMemoryHooks {
    // Optional custom region allocator/deallocator pair. When both are set,
    // they replace posix_memalign/free for pool-allocated RDMA regions.
    // `alignment` is a power-of-two byte alignment (at least 4096).
    // `alloc_region` must return a 4096-byte-aligned address, or nullptr on
    // failure (optionally setting errno).
    std::function<void*(size_t alignment, size_t bytes)> alloc_region;
    std::function<void(void* addr, size_t bytes)> free_region;

    // Optional hooks invoked around RDMA MR lifecycle for pool regions:
    // - `on_region_registered` is called right after ibv_reg_mr succeeds.
    //   Return 0 on success; non-zero fails region creation and rolls back
    //   ibv_dereg_mr and region memory.
    // - `on_region_unregistered` is called after ibv_dereg_mr succeeds and
    //   before the underlying region memory is freed (including deferred
    //   deregistration retries in SRQ).
    std::function<int(void* addr, size_t bytes)> on_region_registered;
    std::function<void(void* addr, size_t bytes)> on_region_unregistered;
};

// Configure global RDMA memory hooks. Must be called before
// GlobalRdmaInitializeOrDie(). Passing a default-constructed RdmaMemoryHooks
// resets to default behavior.
// Returns 0 on success, -1 on error (errno=EINVAL if only one of
// alloc_region/free_region is set; errno=EBUSY if RDMA is already initialized).
int SetRdmaMemoryHooks(const RdmaMemoryHooks& hooks);

// Return a copy of the currently installed RDMA memory hooks.
RdmaMemoryHooks GetRdmaMemoryHooks();

// Extend the RDMA block_pool with a user-provided memory region when
// FLAGS_rdma_memory_pool_user_specified_memory is true.
// `region_size` is in MB. Caller retains ownership if registration fails.
void* UserExtendBlockPool(void* region_base, size_t region_size,
                          int block_type);

// Initialize RDMA environment
// Exit if failed
void GlobalRdmaInitializeOrDie();

// Initialize RDMA polling mode with tag
bool InitPollingModeWithTag(bthread_tag_t tag,
                            std::function<void(void)> callback = nullptr,
                            std::function<void(void)> init_fn = nullptr,
                            std::function<void(void)> release_fn = nullptr);

void ReleasePollingModeWithTag(bthread_tag_t tag);

// Register the given memory
// Return the memory lkey for the given memory, Return 0 when fails
// To use the memory in IOBuf, append_user_data_with_meta must be called
// and take the lkey as the data meta
uint32_t RegisterMemoryForRdma(void* buf, size_t len);

// Deregister the given memory
void DeregisterMemoryForRdma(void* buf);

// Get global RDMA context
ibv_context* GetRdmaContext();

// Get global RDMA protection domain
ibv_pd* GetRdmaPd();

// Return lkey of the given address
uint32_t GetLKey(void* buf);

// Return GID Index
uint8_t GetRdmaGidIndex();

// Return Global GID
ibv_gid GetRdmaGid();

// Return Global LID
uint16_t GetRdmaLid();

// Return active MTU of the RDMA port (IBV_MTU_256 .. IBV_MTU_4096).
uint32_t GetRdmaActiveMtu();

// Return suggested comp vector for CQ
int GetRdmaCompVector();

// Return current port number used
uint8_t GetRdmaPortNum();

// Get max_sge supported by the device
int GetRdmaMaxSge();

// Get the vendor ID of the device
uint32_t GetRdmaVendorId();

// Get suggested comp_vector for a new CQ
int GetCompVector();

// If the RDMA environment is available
bool IsRdmaAvailable();

// Whether the startup configuration and the selected device support SRQ.
bool IsSrqAvailable();

// Disable RDMA in the remaining lifetime of the process
void GlobalDisableRdma();

// If the given protocol supported by RDMA
bool SupportedByRdma(std::string protocol);

}  // namespace rdma
}  // namespace brpc
#else
namespace brpc {
namespace rdma {

// Initialize RDMA environment
// Exit if failed
void GlobalRdmaInitializeOrDie();

}  // namespace rdma
}  // namespace brpc
#endif  // if BRPC_WITH_RDMA

#endif  // BRPC_RDMA_HELPER_H
