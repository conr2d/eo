// Copyright 2019 The etcd Authors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "go.etcd.io/raft/v3/tracker/package.h"

namespace go_etcd_io_raft_v3_tracker {

// NewInflights sets up an Inflights that allows up to size inflight messages,
// with the total byte size up to maxBytes. If maxBytes is 0 then there is no
// byte size limit. The maxBytes limit is soft, i.e. we accept a single message
// that brings it from size < maxBytes to size >= maxBytes.
auto NewInflights(int64_t size, uint64_t maxBytes) -> ptr<Inflights> {
  return New<Inflights>(Inflights{.size = size, .maxBytes = maxBytes});
}

// Clone returns an *Inflights that is identical to but shares no memory with
// the receiver.
auto Inflights::Clone(ptr<Inflights> in) -> ptr<Inflights> {
  auto ins = New<Inflights>(*in);
  ins->buffer = eo::append_slice(slice<inflight>{}, in->buffer);
  return ins;
}

// Add notifies the Inflights that a new message with the given index and byte
// size is being dispatched. Full() must be called prior to Add() to verify that
// there is room for one more message, and consecutive calls to Add() must
// provide a monotonic sequence of indexes.
void Inflights::Add(ptr<Inflights> in, uint64_t index, uint64_t bytes) {
  if (Inflights::Full(in)) {
    panic("cannot add into a Full inflights"s);
  }
  auto next = in->start + in->count;
  auto size = in->size;
  if (next >= size) {
    next -= size;
  }
  if (next >= eo::len(in->buffer)) {
    Inflights::grow(in);
  }
  eo::at(in->buffer, next) = inflight{.index = index, .bytes = bytes};
  in->count++;
  in->bytes += bytes;
}

// grow the inflight buffer by doubling up to inflights.size. We grow on demand
// instead of preallocating to inflights.size to handle systems which have
// thousands of Raft groups per process.
void Inflights::grow(ptr<Inflights> in) {
  auto newSize = eo::len(in->buffer) * 2;
  if (newSize == 0) {
    newSize = 1;
  } else if (newSize > in->size) {
    newSize = in->size;
  }
  auto newBuffer = eo::make_slice<inflight>(newSize);
  eo::copy(newBuffer, in->buffer);
  in->buffer = newBuffer;
}

// FreeLE frees the inflights smaller or equal to the given `to` flight.
void Inflights::FreeLE(ptr<Inflights> in, uint64_t to) {
  if (in->count == 0 || to < eo::at(in->buffer, in->start).index) {
    // out of the left side of the window
    return;
  }

  auto idx = in->start;
  int64_t i{};
  uint64_t bytes{};
  for (i = 0; i < in->count; i++) {
    if (to < eo::at(in->buffer, idx).index) { // found the first large inflight
      break;
    }
    bytes += eo::at(in->buffer, idx).bytes;

    // increase index and maybe rotate
    auto size = in->size;
    if (idx++; idx >= size) {
      idx -= size;
    }
  }
  // free i inflights and set new start index
  in->count -= i;
  in->bytes -= bytes;
  in->start = idx;
  if (in->count == 0) {
    // inflights is empty, reset the start index so that we don't grow the
    // buffer unnecessarily.
    in->start = 0;
  }
}

// Full returns true if no more messages can be sent at the moment.
auto Inflights::Full(ptr<Inflights> in) -> bool {
  return in->count == in->size || (in->maxBytes != 0 && in->bytes >= in->maxBytes);
}

// Count returns the number of inflight messages.
auto Inflights::Count(ptr<Inflights> in) -> int64_t {
  return in->count;
}

// reset frees all inflights.
void Inflights::reset(ptr<Inflights> in) {
  in->start = 0;
  in->count = 0;
  in->bytes = 0;
}

} // namespace go_etcd_io_raft_v3_tracker
