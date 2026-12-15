# GSP GMC tracepoints

`nvidia_rs` exposes static tracepoints at the GA10x GMC/NVDM message-queue
boundary. They are unconditional C `TRACE_EVENT`s behind the tracepoint static
key: when no ftrace/perf/BPF consumer has enabled an event, the call site only
executes the disabled-key branch.

| Event | When |
|---|---|
| `nvidia_rs:nv_gsp_gmc_tx` | After a command record was published to the GMC command queue. |
| `nvidia_rs:nv_gsp_gmc_rx` | After `recv_gmc()` read one complete, non-stale status record. |
| `nvidia_rs:nv_gsp_gmc_tx_fail` | A send attempt failed before publishing, or failed ambiguously after the queue head write; covers `send_gmc_until` and pre-staging rejects in `push_gmc_record`. |
| `nvidia_rs:nv_gsp_gmc_rx_poll` | A status-queue receive returned empty, was incomplete, failed a shared-memory/queue check, or retired stale (`MCTP_MAGIC_SEEN`) records. |
| `nvidia_rs:nv_gsp_gmc_doorbell` | A GMC queue register write: command queue head publish (`kind=0`) or status queue tail consume/reset (`kind=1`), including a refused BAR0 write (`ok=0`). |
| `nvidia_rs:nv_gsp_gmc_event` | A status record was classified as awaited, an RM RPC event, a GMCAPI event, an oversized GMCAPI event, or an ignored NVDM type. |
| `nvidia_rs:nv_gsp_gmc_init` | GMC boot milestones: status queue linked, `GSP_INIT` sent, `GSP_INIT` answered. |
| `nvidia_rs:nv_gsp_mmio` | A BAR0 32-bit register read or write (`nv_rs_pci_read32[_irq]`, `nv_rs_pci_write32[_irq]`, and the suspend-revoked write path). |

These cover failed sends that never published a command, empty/incomplete
polls, stale records retired without being returned, queue doorbell writes,
decoded async event records, and `GSP_INIT` milestones. They cover the Rust GMC
transport (`ga10x_gsp.rs`); the legacy 580 queue layout is not instrumented.

## Enabling

The events are disabled by default behind the tracepoint static key. They are
available only while `nvidia_rs` is loaded.

```sh
# ftrace / trace-cmd
trace-cmd record -e nvidia_rs:nv_gsp_gmc_tx -e nvidia_rs:nv_gsp_gmc_rx
# or per event under /sys/kernel/tracing/events/nvidia_rs/
echo 1 > /sys/kernel/tracing/events/nvidia_rs/nv_gsp_gmc_tx/enable
```

A BPF tracepoint program can attach by the same `nvidia_rs` / `nv_gsp_gmc_tx`
pair. `/home/packy/build/gsp-tap` is the Aya/eBPF userspace tracer and decoder
for these events.

## Payload events: `nv_gsp_gmc_tx`, `nv_gsp_gmc_rx`, `nv_gsp_gmc_tx_fail`

`nv_gsp_gmc_tx` and `nv_gsp_gmc_rx` share this `TP_STRUCT__entry` layout:

| Offset (x86_64) | Field | Meaning |
|---:|---|---|
| 0 | `struct trace_entry ent` | Common 8-byte trace entry. |
| 8 | `u32 gpu_id` | Domain/bus/slot id from `nv_rs_pci_gpu_id()`; `0xffffffff` if absent. |
| 12 | `u32 len` | NVDM payload length in bytes. |
| 16 | `u8 nvdm_type` | NVDM type (`0x25` RM RPC, `0x26` GMCAPI). |
| 24 | `const u8 *payload` | Pointer to the NVDM payload (after the 0x18-byte MCTP/NVDM element header). |

`nv_gsp_gmc_tx_fail` keeps the same payload concept and adds the failure details:

| Offset (x86_64) | Field | Meaning |
|---:|---|---|
| 0 | `struct trace_entry ent` | Common 8-byte trace entry. |
| 8 | `u32 gpu_id` | GPU id. |
| 12 | `u32 len` | NVDM payload length that was staged or would have been sent (includes the 0x20-byte RPC header for RM RPC rejects). |
| 16 | `int err` | errno returned to the caller (`-110` ETIMEDOUT, `-7` E2BIG, `-14` EFAULT, `-22` EINVAL, `-19` ENODEV, `-5` EIO). |
| 20 | `u32 nv_status` | `QueueError::nv_status()` when applicable (`0x3` busy/retry, `0x3a` invalid param, `0x40` invalid state, `0xffff` nvdriver-only memory/reg-write); `0` for pre-send/encode/deadline cases. |
| 24 | `u8 nvdm_type` | NVDM type (`0x25` or `0x26`). |
| 25 | `u8 reason` | Failure reason, see table below. |
| 26 | `u8 published` | Caller's publication classification: `0` guaranteed not published, `1` ambiguous (counted as published and marked stale). |
| 27 | `u8 reserved` | Zero. |
| 32 | `const u8 *payload` | Staged NVDM payload pointer; **NULL** for pre-staging failures (`TOO_LARGE`/`ENCODE`). |

`reason` values for `nv_gsp_gmc_tx_fail`:

| Value | Name | Meaning |
|---:|---|---|
| 0 | `DEADLINE_BEFORE_SEND` | Shared RPC deadline already expired before `send_command`; nothing staged/published. |
| 1 | `TOO_LARGE` | Record exceeds the per-message `max` before staging or queue validation; `payload` is NULL. |
| 2 | `ENCODE` | RPC header encode failed before staging; `payload` is NULL. |
| 3 | `BUSY` | Command queue had no room until the wait deadline (`QueueError::BusyRetry`). |
| 4 | `MEMORY` | Shared-memory queue copy failed (`QueueError::Memory`). |
| 5 | `HEAD_REFUSED` | Command-head BAR0 write refused (`QueueError::RegWrite`). |
| 6 | `DEADLINE_BEFORE_PUBLISH` | Head doorbell write skipped because the shared deadline expired (`QueueError::RegWrite` + expired). |
| 7 | `QUEUE` | Any other queue error (e.g. `InvalidState`); `published=1` reflects the caller's ambiguous-publication rule. |

The payload pointer is **not** copied into the trace record and is not safe to
dereference after the tracepoint callback returns. It is exposed for BPF
programs that read it during the callback (for example with
`bpf_probe_read_kernel_buf` into a BPF ring buffer). The pointer is valid for
all `len` bytes until the wrapper returns (or NULL in the pre-staging cases
noted above). The trace record therefore stays fixed-size: enabling the events
does not put up-to-64 KiB RPC bodies into the ftrace ring buffer.

## Scalar events

Field offsets below are relative to the trace event context on x86_64
(`struct trace_entry` is the first 8 bytes).

### `nv_gsp_gmc_rx_poll`

| Offset | Field | Meaning |
|---:|---|---|
| 8 | `u32 gpu_id` | GPU id. |
| 12 | `u32 stale` | Number of stale records retired in this receive call (for `STALE`, otherwise 0). |
| 16 | `u32 nv_status` | `QueueError::nv_status()` for `MEMORY`/`ERROR`; 0 otherwise. |
| 20 | `u8 outcome` | See table. |
| 21 | `u8 reserved` | Zero. |
| 22 | `u16 reserved2` | Zero. |

`outcome` values:

| Value | Name | Meaning |
|---:|---|---|
| 0 | `EMPTY` | Status queue had no record. **High volume:** this fires on every poll spin while waiting for a reply; enable it deliberately. |
| 1 | `INCOMPLETE` | Head record is not yet published whole; left queued. |
| 2 | `MEMORY` | Shared-memory status read/mark write failed; nothing consumed. |
| 3 | `ERROR` | Other `GspMsgQueueReceiveStatus` error (header/visibility/retirement), `nv_status` has the queue error. |
| 4 | `STALE` | One or more stale (`MCTP_MAGIC_SEEN`) records were retired; `stale` is the count. A `rx` event may follow if a record was then read. |

`STALE` is emitted before the final outcome of the same receive call, so a
receive that retires stale records and then reads a record emits
`rx_poll(STALE)` followed by `rx`.

### `nv_gsp_gmc_doorbell`

| Offset | Field | Meaning |
|---:|---|---|
| 8 | `u32 gpu_id` | GPU id. |
| 12 | `u32 reg` | BAR0 register offset (`NV_PGSP_QUEUE_HEAD(i)` / `NV_PGSP_MSGQ_TAIL(i)`). |
| 16 | `u32 value` | Value written (the head/tail counter or reset value 0). |
| 20 | `u8 kind` | `0` command queue head (publish / tx_create reset), `1` status queue tail (consume / rx_link reset). |
| 21 | `u8 ok` | `1` if the BAR0 write succeeded, `0` if it was refused. |
| 22 | `u16 reserved` | Zero. |

The doorbell event fires at the register write, so a successful publish emits
`doorbell` before the corresponding `tx` event.

### `nv_gsp_gmc_event`

| Offset | Field | Meaning |
|---:|---|---|
| 8 | `u32 gpu_id` | GPU id. |
| 12 | `u32 code` | RM RPC function or GMCAPI command ID; `expected` function/command for `AWAITED`; 0 for `IGNORED`. |
| 16 | `u32 aux` | RM RPC event sequence, GMCAPI data `size`, or expected sequence for `AWAITED`; 0 for `IGNORED`. |
| 20 | `u8 kind` | See table. |
| 21 | `u8 nvdm_type` | NVDM type of the record (`0x25` RM RPC, `0x26` GMCAPI, or other for ignored). |
| 22 | `u16 reserved` | Zero. |

`kind` values:

| Value | Name | Meaning |
|---:|---|---|
| 0 | `AWAITED` | Record matches the awaited RPC/GMCAPI `(code, sequence)`. |
| 1 | `RPC` | RM RPC event (`code`=function, `aux`=sequence); handled by `rpc_event_gmc`. |
| 2 | `GMC` | GMCAPI event request (`code`=command, `aux`=declared data size); handled by `gmc_event_gmc`. |
| 3 | `GMC_OVERSIZED` | GMCAPI event declares more data than the record holds. |
| 4 | `IGNORED` | Other NVDM type or undecodable record; dropped. |

### `nv_gsp_gmc_init`

| Offset | Field | Meaning |
|---:|---|---|
| 8 | `u32 gpu_id` | GPU id. |
| 12 | `u32 status` | `GSP_INIT` NV status for `ANSWERED`; 0 otherwise. |
| 16 | `u32 a` | `QUEUE_LINKED`: status queue `msgCount`; `REQUEST_SENT`: request bytes; `ANSWERED`: static info bytes. |
| 20 | `u32 b` | `QUEUE_LINKED`: elapsed ms since booter-load; `REQUEST_SENT`: sequence; `ANSWERED`: elapsed ms since booter-load. |
| 24 | `u8 stage` | See table. |
| 25 | `u8 reserved0` | Zero. |
| 26 | `u8 reserved1` | Zero. |
| 27 | `u8 reserved2` | Zero. |

`stage` values:

| Value | Name | Meaning |
|---:|---|---|
| 0 | `QUEUE_LINKED` | Status queue `msgqRxLink` succeeded; `a=msgCount`, `b=elapsed ms`. |
| 1 | `REQUEST_SENT` | `GMCAPI GSP_INIT` request published; `a=bytes`, `b=sequence`. |
| 2 | `ANSWERED` | Matching `GSP_INIT` response received; `status=NV_STATUS`, `a=static info bytes`, `b=elapsed ms`. |

### `nv_gsp_mmio`

| Offset | Field | Meaning |
|---:|---|---|
| 8 | `u32 gpu_id` | GPU id. |
| 12 | `u32 offset` | BAR0 register offset. |
| 16 | `u32 value` | Value read or written. |
| 20 | `u8 write` | `0` read, `1` write. |
| 21 | `u8 ok` | `1` if the access completed, `0` if the accessor returned an error. |
| 22 | `u16 reserved` | Zero. |

The event fires on successful accesses and on failed BAR0 accessor calls (with
`ok=0` and `value=0` for reads); invalid arguments (`NULL` pointer or
unaligned offset) are rejected before the tracepoint. It is intentionally
behind the tracepoint static key, so disabled tracing adds only the disabled
key branch to the BAR0 accessors.

## Example

A minimal bpftrace probe that counts messages by direction and type:

```sh
sudo bpftrace -e '
tracepoint:nvidia_rs:nv_gsp_gmc_tx { @tx[args->nvdm_type] = count(); }
tracepoint:nvidia_rs:nv_gsp_gmc_rx { @rx[args->nvdm_type] = count(); }
tracepoint:nvidia_rs:nv_gsp_gmc_tx_fail { @fail[args->reason, args->published] = count(); }
interval:s:5 { exit(); }
'
```

For raw payload bytes, attach a BPF tracepoint program and read
`args->payload[0..args->len]` while the program runs. Do not log the payload
pointer itself as a persistent value. `gsp-tap` copies up to 512 bytes into a
ring buffer and decodes RM RPC/GMCAPI headers and the scalar events.
