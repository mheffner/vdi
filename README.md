# VDI — VAPI Device Interface

VDI is a C library for high-performance message passing over InfiniBand networks. It presents a simple point-to-point and collective communication API, abstracting the Mellanox VAPI/InfiniBand layer for use in distributed scientific computing environments.

## Overview

VDI targets clusters where processes on multiple nodes need low-latency, high-bandwidth communication. It supports both small and large messages through separate optimized paths, asynchronous operations, collective barriers, and optional checkpoint/restore.

## Architecture

### Components

| Component | Files | Purpose |
|-----------|-------|---------|
| Device | `vdiinit.c/h`, `vdipriv.h` | HCA initialization, QP management, overall device state |
| Communicators | `vdicomm.c/h` | Per-peer connection channels, QP properties, sync state |
| Short Messages (SMSG) | `vdismsg.c/h` | Fast path for messages ≤2 KB via pre-allocated buffer pools |
| Multipart Messages (MPMSG) | `vdimpmsg.c/h` | Chunked sliding-window transfer for large messages |
| Completion Queue | `vdicq.c/h` | CQ polling, async event callbacks |
| Memory | `vdimem.c/h` | Memory registration caching, RDMA key management |
| Buffers | `vdivbuf.c/h` | Virtual buffer zone management, wire-mapped RDMA buffers |
| PBA | `vdipba.c/h` | Pre-allocated buffer arrays with credit-based flow control |
| Checkpoint | `vdichkpt.c/h` | Freeze/restore device state for process migration |
| SMP | `vdismp.c/h` | Shared-memory fast path for same-node communication |
| MPC | `src/mpc/mpc.c` | Meta Protocol Coordinator — bootstraps connections between ranks |

### Message Paths

**Short messages (≤2 KB):** data is copied into a pre-registered PBA buffer and posted directly to the QP. Frame headers carry size, flags, and flow-control credits to manage the circular receive buffer at the peer.

**Large messages (>2 KB):** the payload is broken into chunks (default 10 MB) and transferred using a sliding-window protocol inspired by TCP slow-start. The sender pipelines up to `window_length` (default 20) chunks in-flight and advances the window as acknowledgments arrive.

### Collective Operations

The barrier (`vdi_coll_barrier`) uses a binary tree algorithm implemented with InfiniBand RDMA Fetch-and-Add atomics — no message queues are used. The upstroke atomically increments a parent's counter; once the root detects all children ready it sends an echo downstroke. Round-trip complexity is O(2 log₂ N).

## Public API

### Lifecycle

```c
vdi_dev_t *dev;
vdi_create(&dev);
vdi_init(dev, rank, ncomms, ib_port);
vdi_enable(dev, mpc_server, mpc_port);   /* connects via MPC bootstrap */
/* ... use ... */
vdi_uninit(dev);
vdi_destroy(dev);
```

### Point-to-Point

```c
/* Synchronous */
vdi_send(dev, commid, buf, len, tag);
vdi_recv(dev, commid, buf, len, tag, &status);

/* Asynchronous */
vdi_async_handle_t hnd;
vdi_async_send(dev, commid, buf, len, tag, &hnd);
vdi_async_recv(dev, commid, buf, len, tag, &hnd);
vdi_async_wait(hnd);          /* block until complete */
vdi_async_poll(hnd);          /* non-blocking check   */
vdi_async_cancel(hnd);

/* Probe for an incoming message without receiving */
vdi_probe(dev, &status, commid, tag, block);
```

`commid` accepts `VDI_COMM_ANY` (match any peer); `tag` accepts `VDI_TAG_ANY`.

### Collectives

```c
vdi_coll_set_t *cs;
vdi_coll_set_create(dev, my_rank, commids, n, &cs);
vdi_coll_barrier(dev, cs);
vdi_coll_set_destroy(dev, cs);
```

### Memory Registration

```c
vdi_mem_handle_t hnd;
vdi_memory_register(dev, addr, len, &hnd);
/* RDMA operations may now target addr..addr+len */
vdi_memory_deregister(dev, hnd);
```

### SMP (same-node) Allocation

```c
void *p = vdi_smp_malloc(dev, size);
vdi_smp_free(dev, p);
```

## Configuration

VDI reads `/etc/vdi.conf` at initialization. Key defaults (see `vdiconsts.h`):

| Parameter | Default | Description |
|-----------|---------|-------------|
| SMSG buffer size | 2 KB | Short-message threshold and buffer size |
| SMSG buffers/direction | 32 | PBA pool depth |
| Chunk size (MPMSG) | 10 MB | Large-message chunk size |
| Window length | 20 | Max in-flight MPMSG chunks |
| Virtual buffers | 1000 × 2 KB | General-purpose buffer pool |
| CQ size | 40 000 | Completion queue depth |

## Build-time Options

| Flag | Effect |
|------|--------|
| `WITH_CHKPT` | Checkpoint/restore support |
| `WITH_SMP` | Shared-memory intra-node fast path |
| `WITH_MEMCACHE` | Malloc-hook-based memory registration cache |
| `WITH_PROFILE` | Internal performance counters |

## Building

```sh
./autogen.sh
./configure
make
```

Requires the Mellanox VAPI InfiniBand SDK and the `uck` utility library (included under `src/uck`).
