// RUN: dynamatic-opt --handshake-place-buffers="algorithm=on-merges timing-models=%S/../../../data/components.json" --remove-operation-names %s --split-input-file | FileCheck %s

// A merge with several inputs gets an opaque and a transparent slot on its
// output.

// CHECK-LABEL:   handshake.func @mergeTwoInputs(
// CHECK:           %[[FORK:.*]]:2 = fork [2]
// CHECK:           %[[MERGE:.*]] = merge %[[FORK]]#0, %[[FORK]]#1 : <>
// CHECK:           %[[DV:.*]] = buffer %[[MERGE]], bufferType = ONE_SLOT_BREAK_DV, numSlots = 1, dvLatency = 1 : <>
// CHECK:           %[[R:.*]] = buffer %[[DV]], bufferType = ONE_SLOT_BREAK_R, numSlots = 1, dvLatency = 0 : <>
// CHECK:           end %[[R]] : <>
handshake.func @mergeTwoInputs(%start: !handshake.control<>) -> !handshake.control<> {
  %fork:2 = fork [2] %start : <>
  %merge = merge %fork#0, %fork#1 : <>
  end %merge : <>
}

// -----

// A merge with a single input (the entry of a block with one predecessor)
// closes no cycle and gets no buffers.

// CHECK-LABEL:   handshake.func @mergeOneInput(
// CHECK-NOT:       buffer
// CHECK:           end
handshake.func @mergeOneInput(%start: !handshake.control<>) -> !handshake.control<> {
  %merge = merge %start : <>
  end %merge : <>
}

// -----

// Same for a mux with a single data input.

// CHECK-LABEL:   handshake.func @muxOneInput(
// CHECK-NOT:       buffer
// CHECK:           end
handshake.func @muxOneInput(%sel: !handshake.channel<i1>, %a: !handshake.channel<i32>) -> !handshake.channel<i32> {
  %mux = mux %sel [%a] : <i1>, [<i32>] to <i32>
  end %mux : <i32>
}

// -----

// A data merge with two inputs is buffered like the control one.

// CHECK-LABEL:   handshake.func @dataMergeTwoInputs(
// CHECK:           %[[MERGE:.*]] = merge %{{.*}}, %{{.*}} : <i32>
// CHECK:           %[[DV:.*]] = buffer %[[MERGE]], bufferType = ONE_SLOT_BREAK_DV, numSlots = 1, dvLatency = 1 : <i32>
// CHECK:           %[[R:.*]] = buffer %[[DV]], bufferType = ONE_SLOT_BREAK_R, numSlots = 1, dvLatency = 0 : <i32>
// CHECK:           end %[[R]] : <i32>
handshake.func @dataMergeTwoInputs(%a: !handshake.channel<i32>, %b: !handshake.channel<i32>) -> !handshake.channel<i32> {
  %merge = merge %a, %b : <i32>
  end %merge : <i32>
}
