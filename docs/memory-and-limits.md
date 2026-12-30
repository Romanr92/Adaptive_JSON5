# Memory, limits and failure behavior

This page is for people who import the library, through the simple
`json5_document` API or the explicit `parse_document` API. It explains what you
provide, what the limits mean, and what happens when a parse fails. Internal design
reasons are in [ADR 0003](../core/docs/adr-0003-storage-and-budget-decisions.md)
and [ADR 0004](adr/0004-simple-api-and-umbrella-header.md).

Everything here describes current behavior, implemented and documented in the
public headers.

## Simple API: `json5_document` (current behavior)

Include `adaptive_json5/adaptive_json5.hpp` and link `AdaptiveJSON5::parser`.

### Parse into a buffer

```cpp
static unsigned char memory[16384];

const auto parsed = adaptive_json5::json5_document::parse({text, text_size}, memory, sizeof(memory));
```

- **The buffer** can be any writable bytes; alignment is handled inside. It holds a
  small control block at its start and every allocation of the document. It must
  stay alive, and must not be used for anything else, until the document is
  destroyed. After that, or after a failed parse, it can be reused.
- **The input** is only read during the call; the document keeps its own copies.
  Input and buffer must not overlap (`wrong_type_or_access`).
- **Options** are the same `parse_options` as for `parse_document`, and every limit
  below applies. A buffer that is too small reports `allocation_failure`; a
  configured limit reports `resource_limit`.
- **Sizing:** parse your largest real documents with a generous buffer and read
  `peak_bytes()`. Size the buffer from that value, plus a margin for the control
  block and alignment, which `peak_bytes()` does not count.
- **Ownership:** a `json5_document` can be moved but not copied or assigned. A
  moved-from document is empty and reports zero bytes.

### Read values

```cpp
const adaptive_json5::json5_value root = parsed.value_if()->root();

const auto port = root.member("server").member("port").as_int64();   // result<std::int64_t>
const auto first = root.member("hosts").at(0).as_string(name, sizeof(name));
```

- `member(name)`, `at(index)`, `size()`, `kind()` and `is_null()` … `is_object()`
  navigate. A failed step returns a `json5_value` that holds the error, so steps can be
  chained and the final read reports it. `ok()` and `error_if()` check a step directly.
- **Duplicate names:** JSON5 allows an object to repeat a member name, and the
  document keeps every member. `member(name)` then reports `wrong_type_or_access`
  with `access_reason()` `duplicate_member` instead of choosing one. Walk the object with
  `children()` and read each member's `name()` to see all of them.
- `as_bool`, `as_int64` and `as_uint64` read exactly; `1.0` is an integer, `1.5`
  is not. `as_double` and `as_float` round once, directly to the target type.
  `as_string(buffer, capacity)` writes UTF-8 without a terminating NUL and reports
  `resource_limit` when the buffer is too small.
- **Numbers and scratch memory.** Most numbers are read without any memory: those
  within Clinger's range (up to 2^53 with a power of ten up to 22; for `float`, 2^24
  and 10), and, with `ADAPTIVE_JSON5_EISEL_LEMIRE` on, decimals of up to 19 digits
  (leading zeros count) with a normal, finite result. Longer spellings, subnormal
  results such as `1e-310`, out-of-range values and rare cases the fast approximation
  cannot decide borrow temporary scratch. The plain `as_double()` / `as_float()` take it from the
  document's storage and give it back before returning, so repeated reads never use
  up a caller buffer; they can raise `peak_bytes()` once. `as_double(scratch)` and
  `as_float(scratch)` use your own provider instead and never touch the document;
  with an empty `storage_callbacks{}` they report `allocation_failure` for numbers
  that need scratch. See [ADR 0005](adr/0005-allocation-free-number-reads.md).
- **Threads.** Several threads may navigate and read one document at the same time.
  The exception is the plain `as_double()` / `as_float()` on numbers that need
  scratch, because they use the document's storage. The digit count alone does not
  tell you which numbers those are, so when threads share a document whose numbers
  you don't control, give each thread its own provider through `as_double(scratch)` /
  `as_float(scratch)`. Moving or destroying the document must not overlap with any
  read.
- `member(name)` looks at each member once, so a lookup costs time proportional to
  the object's size.
- **Visiting every element or member:** use `children()`, not an `at(i)` loop. `at(index)`
  walks from the first element, so one call costs time proportional to `index`, and a
  loop over all elements takes time proportional to the square of the array's size
  (about 2.4 ms for 1023 elements, measured on x86-64). `children()` returns a
  `json5_iterator` whose `next()` does constant work, so a full walk is linear:

  ```cpp
  auto it = root.member("hosts").children();      // arrays and objects, in source order
  for (;;)
  {
    const auto step = it.next();                   // result is not assignable: one per call
    if (!step.has_value())
    {
      break;                                       // held error, wrong_type or damaged list
    }
    if (!step.value_if()->has_value())
    {
      break;                                       // end of the walk
    }
    const adaptive_json5::json5_value& host = **step.value_if();
    // ...
  }
  ```

  `next()` returns an empty optional at the end, and keeps doing so. It reports a held
  error or `wrong_type` (scalar) instead of a child.
- **Member names:** `name(buffer, capacity)` copies the decoded name of an object member
  as UTF-8, like `as_string()`. Together with `children()` it lists every member of an
  object, duplicate names included, which `member(name)` cannot do:

  ```cpp
  char key[64];
  const auto name = member.name(key, sizeof(key));   // result<std::string_view>
  ```

  The root and array elements have no name and report `wrong_type`; a too-small buffer
  reports `resource_limit`, and an unpaired surrogate reports `encoding`. The iterator borrows the document like
  a `json5_value`, allocates nothing, and cannot be copied or moved (#154).
- A `json5_value` borrows its document: don't keep it after the document is
  destroyed or moved.

### Errors and warnings as text

```cpp
char message[128];
const auto text_view = adaptive_json5::describe(*parsed.error_if(), {text, text_size}, message);
// "line: 1, column: 5: unexpected end of input"
```

- `describe` writes `line: L, column: C: message` into your buffer, NUL-terminated,
  and returns a view of it. A buffer that is too short gets the shortened text. Pass
  the same input that was parsed: the document keeps no copy of it unless you ask
  for source retention.
- Valid documents can still carry warnings, for example a raw U+2028 or U+2029
  inside a string (JSON5 specification, section 5.2). Read them with
  `warning_count()` and `warning(index)`, and turn each into
  `line: L, column: C: warning: message` with `describe`.

### Advanced use

`values()` returns the full `document`: iteration over every member, exact numbers,
conversion options and source spans. `current_bytes()` and `peak_bytes()` report the
document's memory. `parse_document`, described next, parses with your own storage
callbacks instead of a buffer.

## What you provide

`parse_document` never uses a global heap. You supply memory through three objects:

| Object | Purpose |
|---|---|
| `storage_callbacks` | Your allocate and deallocate functions, plus a context pointer. Both are `noexcept`. Allocate returns `result<void*>`: aligned storage on success, or a failed `result` when memory is unavailable. |
| `accounted_storage` | Wraps your callbacks, enforces the byte ceiling and reports `current_bytes()` and `peak_bytes()`. It must stay at a stable address, and it must outlive every document parsed through it. |
| `parse_options` | Syntax mode, duplicate-name policy and `resource_limits`. `accounting.byte_limit()` must equal `options.limits.max_owned_bytes`. |

```cpp
#include "adaptive_json5/parser.hpp"

using namespace adaptive_json5;

// my_allocate / my_deallocate are your noexcept functions, e.g. backed by a static pool.
storage_callbacks callbacks{&my_pool, &my_allocate, &my_deallocate};

parse_options options{};                       // JSON5 mode, default limits
accounted_storage accounting{callbacks, options.limits.max_owned_bytes};

const auto parsed = parse_document({text, text_size}, options, accounting);
if (!parsed.has_value())
{
  const error& failure = *parsed.error_if();   // code, offset, reason; nothing to clean up
  // ... report, then return or try again
}
```

### Value indices and storage identity

Obtain a `value_index` through `value_view::index()` after root access, lookup or
iteration. Default construction produces an unset index; constructing a valid
index from an arbitrary number is not supported. Array element ordinals remain
ordinary numeric positions.

Index-taking document access checks unset state, storage identity and then bounds.
An unset index or a same-storage position outside its records reports
`wrong_type_or_access` with `index_out_of_range`. An index from another live
document reports `foreign_index`, even when its position is in range; its diagnostic
text is "index belongs to another document". A default view's `index()` reports
`invalid_argument`. Issuing or checking an index allocates nothing.

The identity token is allocated before the first record allocation through the
same caller provider. It requests one byte with alignment one and counts as one
owned byte and one outstanding allocation. Failed first record allocation releases
the pending token. Growth preserves the token. Moving a document transfers its
indices to the destination; the moved-from document rejects them, and internal
reuse allocates a new token. Views and iterators still become invalid on a move.
Records and their storage are released before the token. Destroying the document
ends its indices' validity; token address reuse does not provide stale-handle
protection after destruction.

For caller buffers, include the token's one byte and any additional alignment
padding before the record block, alongside control-block and other allocation
overhead. `peak_bytes()` includes the requested token byte but excludes provider
metadata and alignment padding. `make_buffer_document_storage()` places the
control block and exposes the remaining slice to the arena; it does not calculate
a required size for a whole document. No fixed document-sizing formula is exposed.
Measure with the target's current record layout; record size depends on the ABI
and library revision. Do not assume a fixed size across releases.

### Migrating a pointer-returning allocator

Earlier releases also accepted an allocate callback returning `void*`, with
`nullptr` meaning failure. That form was removed
([ADR 0007](adr/0007-public-api-storage-abi-and-index-identity.md)); there is now
one allocate callback, and it returns `result<void*>`. Wrap an existing function:

```cpp
// Before: void* my_allocate(void* context, std::size_t bytes, std::size_t alignment) noexcept;
result<void*> my_allocate_result(void* context, std::size_t bytes, std::size_t alignment) noexcept
{
  void* const address = my_allocate(context, bytes, alignment);
  if (address == nullptr)
  {
    return result<void*>::failure(error::without_location(error_code::allocation_failure));
  }
  return result<void*>::success(address);
}

storage_callbacks callbacks{&my_pool, &my_allocate_result, &my_deallocate};
```

Report `allocation_failure` when your provider is out of memory. Do not report
`resource_limit` for that case: `resource_limit` means the configured byte budget
of `accounted_storage` was reached. Creating the failure allocates nothing. The
returned address must have the requested alignment and must be released through
the paired deallocate callback with the same size and alignment.

### One call on hosted systems (optional)

On desktop or server systems that have a global heap, the optional hosted component
parses in a single call. Build it with `-DADAPTIVE_JSON5_BUILD_HOSTED=ON` and link
`AdaptiveJSON5::hosted`; the README's
[memory switch tutorial](../README.md#memory-switch-adaptive_json5_build_hosted)
shows how to turn it on and off:

```cpp
#include "adaptive_json5/hosted/parse.hpp"

const auto parsed = adaptive_json5::hosted::parse({text, text_size});   // default options
if (parsed.has_value())
{
  const adaptive_json5::json5_value root = parsed.value_if()->root();
}
```

- `hosted::parse(input, options = {})` parses exactly like `parse_document`: same
  limits, errors and warnings.
- It returns the same `json5_document` as the caller-buffer path, owning its heap
  storage, so nothing else has to stay alive. It can be moved; `current_bytes()` and
  `peak_bytes()` report its memory.
- Memory comes from `::operator new(std::nothrow)`, still bounded by
  `max_owned_bytes`. A small control block per call is not counted against it.
- This component uses the global heap, so it is never part of the embedded parser
  library. On targets without a reliable heap, use `parse_document` with your own
  storage as shown above.

## Failure behavior (current behavior)

**Each call to `parse_document` stands alone.** There is no parser object to
reset, and no partial state survives a failed call.

When a call fails:

- **No document is returned,** not even part of one. You receive only the
  `error` value.
- **Everything the call allocated is released before it returns.**
  `accounting.current_bytes()` is back to what it was before the call.
- **Earlier documents are not affected.** Documents you already parsed through
  the same `accounted_storage` stay valid and keep their memory.
- **The `accounted_storage` remains usable.** To try again, for example with
  raised limits, call `parse_document` again with the same or a new accounting
  object. Nothing has to be reset or rolled back first.
- **`peak_bytes()` keeps the highest value reached,** including during the failed
  call. Use it to size your memory pool.
- **Errors are values, never exceptions,** in every compiler exception mode.

Which error tells you what:

| `error_code` | Meaning | What to do |
|---|---|---|
| `syntax`, `encoding`, `duplicate_policy` | The input is invalid for the selected mode or policy | Fix the input; retrying unchanged gives the same error |
| `resource_limit` | A configured limit or the work budget would be exceeded; `limit_reason()` names it (see [which limit, and where](#which-limit-and-where)) | Raise that limit, or reject the input |
| `allocation_failure` | Your allocate callback returned no memory | Free memory or grow your pool, then retry |
| `wrong_type_or_access` | A wrong call; `access_reason()` says which: `wrong_type`, `absent_member`, `duplicate_member`, `index_out_of_range`, `foreign_index` or `invalid_argument` (for example a `byte_limit()` that doesn't match `max_owned_bytes`) | Fix the call |
| `internal_error` | The library found its own state inconsistent: its two parse passes disagree, a stored link is damaged, or an `accounted_storage` refused a release that matched no allocation | Report it; the result cannot be trusted. Discard the document and, if `accounting.faulted()` is true, the accounting object too |

Each error carries at most one reason, read through the accessor of its code:
`syntax_reason()`, `numeric_reason()`, `limit_reason()` or `access_reason()`. The
accessors of other codes return an empty `std::optional`, so a reason is never
read under the wrong code. Errors are compact (48 bytes on 64-bit hosts) and
contain no pointers into the input.

**A refused release latches a fault.** `accounted_storage` checks every release
before your deallocate callback sees it: a null address, zero bytes, a release
while no block is outstanding, more bytes than the outstanding blocks can hold,
or a last block with a different size. Such a release skips your callback (so it
can never become a double free), leaves the counters unchanged and sets
`faulted()`. From then on every allocation through that object fails with
`internal_error`. Inside the library only `owned_block` releases, exactly once;
release blocks only through it and check `faulted()` after releasing a document
(safety assumption A-09).

**Checking the fault with `json5_document`.** With `json5_document::parse` and
`hosted::parse` the `accounted_storage` lives inside the document and is
destroyed with it, so the check is done in two steps before destruction (#157):

```cpp
doc.release();               // frees every parsed block; the accounting stays alive
if (doc.storage_faulted()) { // reads accounting.faulted(); false after a move
  // discard the buffer and treat it as a library fault (A-06)
}
```

After `release()` the document is empty: `root()` returns an error and
`current_bytes()` is 0. Destroying it afterwards only destroys the control
block. Callers who do not need the check can skip both calls.

**Internally,** the parser state for one call is single-use. A failed call
discards that state as a whole instead of undoing its counters step by step. You
never see this state; the rule is why a fresh call is always the correct retry.

## Limits (current behavior)

All limits are fields of `resource_limits` in
`includes/adaptive_json5/memory/resource_limits.hpp`. Exceeding any of them
returns `resource_limit`, and `limit_reason()` names the limit.

| Limit | Default | What it counts |
|---|---|---|
| `max_input_bytes` | 16384 | The whole input, including whitespace and comments |
| `max_depth` | 512 | Arrays and objects open at the same time; a scalar root has depth 0 |
| `max_nodes` | 1024 | All values, including the root and containers |
| `max_members` | 1024 | Object members across the whole document, duplicates included |
| `max_string_units` | 4096 | Decoded UTF-16 units in **one** string value or member name |
| `max_total_string_units` | 16384 | Decoded UTF-16 units of **all** string values **and** member names together |
| `max_number_bytes` | 1024 | Bytes of one number spelling |
| `max_exponent_digits` | 1024 | Digits of one exponent, leading zeros included |
| `max_owned_bytes` | 524288 | Bytes allocated through the accounting object at the same time |
| `max_diagnostics` | 16 | Retained warnings; one more fails the parse |
| `max_work_units` | 131072 | Total work charged during one call; 8 × `max_input_bytes`, so scale it with the input limit |

**How string units are counted.** Each string value and each member name must fit
`max_string_units` by itself. All of them together must fit
`max_total_string_units` for the whole document. Both are measured after decoding
escapes, in UTF-16 units: a character outside the Basic Multilingual Plane counts
as 2. Internally there is exactly one counter for the total, so both checks always
agree.

**How `max_nodes` and `max_members` relate.** Every member's value is also a value,
so it counts against both limits. An object with N members needs at least N + 1
nodes: one per member value plus the object itself, and nested containers or array
elements add more. The member count of a document is therefore always at most
`max_nodes` − 1, and `max_members` only takes effect when you set it below that.
With the defaults (1024 and 1024), `max_nodes` always triggers first: the largest
object that parses has 1023 members, and a 1024th member fails with
`limit_reason() == nodes`. Use `max_members` when objects should stay smaller than
the document as a whole, for example `max_nodes = 4096` with `max_members = 256`.
This is tested by `J5_047_LimitReason.MembersBindOnlyBelowNodesMinusOne`.

**Allocation-free literals.** `true`, `false` and `null` never call your
allocator. Strings, numbers and the document itself still allocate through it.

**How work is charged.** Each scan of the input (whitespace and comments, every
token, and the second walk over a string that has warnings) is charged exactly
the bytes it reads. A scan never reads past the remaining budget, so a long or
unterminated token under a small budget fails with `resource_limit` instead of
being read to the end. A scan that ends within 3 bytes of the limit also fails
with `resource_limit`, so a budget that is too small never produces a false
syntax error. If you size `max_work_units` from measurements, keep a few units
of headroom.

**Unknown words in value position** (for example `nul`, `trueish`, `None` or
`Nan`) fail with a `syntax` error with reason `unknown_literal`, whose
`source_range` covers the whole word. Only a complete `Infinity` or `NaN` is
reported as `not_allowed_in_strict_json` in strict JSON.

**Warnings.** Every warning is kept. More warnings than `max_diagnostics` fail
the whole parse with `resource_limit` and reason `diagnostics`, located at the
first warning that does not fit. This is the one case where warnings turn valid
input into a failure (J5-017). No document is returned with some of its warnings
missing.

### Which limit, and where

| Reason | Option | Location |
|---|---|---|
| `input` | `max_input_bytes` | none: it concerns the whole input |
| `depth` | `max_depth` | the opening bracket or brace that is one level too deep |
| `nodes` | `max_nodes` | the value that is one too many |
| `members` | `max_members` | the member value that is one too many |
| `string` | `max_string_units` | the character or escape that exceeds the limit |
| `total_string` | `max_total_string_units` | as `string`; reported instead of it when the document total was the smaller limit |
| `number_bytes` | `max_number_bytes` | the number |
| `exponent_digits` | `max_exponent_digits` | the first exponent digit too many |
| `owned_bytes` | `max_owned_bytes` | none: it concerns memory, not input |
| `diagnostics` | `max_diagnostics` | the first warning that does not fit |
| `work` | `max_work_units` | where the budget ran out |
| `output_capacity` | buffer of `as_string`/`describe` | none: reported after parsing |
| `conversion_size` | project limit of numeric conversion | none: reported after parsing |

When a document breaks several rules, the parser reports the first one it meets
in source order; within one string, its length is checked before its warnings.
A scan that a small work budget cuts short reports `work` only for grammar and
UTF-8 errors that the cut can cause; a real allocation failure or another limit
keeps its own code.

**Warning table.** By default (`warning_storage_policy::fixed`), the first
warning allocates a table of `max_diagnostics` entries at once, and it never
grows. That is about 12 bytes per entry on 32-bit targets and 24 bytes on 64-bit
hosts, and the worst case is known when you choose `max_diagnostics`. A document
without warnings allocates nothing for warnings. Tooling that sets a large
`max_diagnostics` but usually sees few warnings can set
`parse_options::warning_storage = warning_storage_policy::adaptive`: the first
warning then allocates `min(max_diagnostics, 64)` entries, and the table doubles
as needed, never past `max_diagnostics`.

### Two passes: count first, then allocate exactly

Each parse reads the input twice. The first pass checks the syntax and every limit
and counts what the document needs, without allocating. The second pass builds the
document into storage reserved once at exactly those sizes.

- **Invalid or over-limit input fails before any allocation**, with two exceptions.
  Syntax errors, trailing content and the size, depth, length and count limits in the
  table above are found in the first pass. Two limits are not:
  - `max_owned_bytes` is enforced by `accounted_storage` when the second pass reserves
    storage, so a document whose exact sizes exceed it fails there, after earlier
    reservations of the same parse (which are released when the parse fails).
  - `max_work_units` is charged in both passes, so a budget that the first pass does not
    exhaust can still run out in the second.
- **A successful parse makes few, fixed-size allocations:** a one-byte identity
  token, a block for all values, one for any open-container frames, plus one per
  string, member name and
  number. Nothing grows or is relocated, so memory pools fragment less.
- **Work:** both passes are charged. The default `max_work_units` of 131072 covers
  every maximum-size (16384-byte) document shape measured for ADR 0003: the
  heaviest, four strings of 4090 units, needs 65 527 units.
- **Duplicate names** are checked in the second pass only. With
  `reject_duplicates`, a document that has a duplicate name **and** another error
  reports the other error (syntax, encoding or limit), not the duplicate. A
  document whose only problem is a duplicate still reports it, with both
  locations.
- **Very deep limits:** with `max_depth` up to 512 (the default), the first pass
  uses no heap. Above 512 it allocates `max_depth / 8 + 1` bytes for its nesting
  state and releases them before the second pass.

### Work budget

The default `max_work_units` is 8 × `max_input_bytes`. If you raise
`max_input_bytes`, raise `max_work_units` in the same proportion. The default work
budgets of number conversion and comparison use the same value.

**Known cost:** with `duplicate_name_policy::reject_duplicates`, checking a large
object costs work that grows with the square of its member count. One object with
1024 members needs about 524 000 work units, so raise `max_work_units` when you
use this policy with large objects.

## Usage pattern: parsing many configuration files

This pattern fits services that read many small configuration or manifest files,
for example at startup and again when a file changes. It uses only current
behavior.

**There is no parser object to keep.** Every `parse_document` call builds its own
internal parser state on the stack, without allocating, and discards it when the
call returns. Creating that state costs almost nothing compared with lexing the
input and building the document, which any parser has to do. What you keep and
reuse across calls is everything that costs something:

| Reused across files | New for each call |
|---|---|
| Your storage provider (pool or arena) | Internal parser state (stack, no allocation) |
| `accounted_storage`, one per provider or arena | Counters for that one parse |
| `parse_options` and its limits | |
| Parsed documents, for as long as you keep them | |

**Recommended flow: parse, extract, release.**

1. **Parse** one file with `parse_document`.
2. **Extract** what your service needs into its own structures: paths, arguments,
   numbers and flags. Use the value API, the checked numeric conversions and
   `utf8_export` for strings. After this step, nothing refers to the document.
3. **Release** the document by letting it go out of scope. A `buffer_arena` needs
   no reset: once the document is destroyed and every allocation from the arena is
   released, the arena reuses its whole buffer for the next file.
4. **Repeat** for the next file.

```cpp
// One arena, created before the loop and reused for every file. It needs no reset:
// when the previous document is destroyed and every allocation is released, the
// arena starts again at the beginning of its buffer, so memory never grows beyond
// the largest file.
for (const config_file& file : files)
{
  accounted_storage accounting{arena.callbacks(), options.limits.max_owned_bytes};

  const auto parsed = parse_document({file.data, file.size}, options, accounting);
  if (!parsed.has_value())
  {
    report(file, *parsed.error_if());              // this file only; others are unaffected
    continue;
  }

  my_config config{};
  if (extract(parsed.value_if()->values, config))  // copy out what you need
  {
    configs.push_back(config);
  }
}                                                  // document destroyed here; the arena is free again
```

In this example, `arena`, `config_file`, `my_config`, `report`, `extract` and
`configs` are your code, not library APIs. The order is what matters: the
`accounted_storage` and the arena must outlive the parsed document.

**What this gives you:**

- **Isolation between files.** A broken or oversized file fails with an error value
  and releases its memory. The next call starts from a clean state, so one bad
  file never affects how the others parse.
- **Memory bounded by the largest file,** not by the sum of all files, because each
  document is released before the next parse.
- **Simple reloading.** When a file changes, call `parse_document` again. There is
  nothing to reset or keep in sync.
- **Parallel parsing without library locks.** Give each thread its own
  `accounted_storage` and provider, or synchronize a shared provider yourself.
  Shared `parse_options` and input bytes are only read.

**Keeping documents instead.** If you keep several documents alive at the same
time, they share their accounting object's `max_owned_bytes`. Size the ceiling for
all retained documents together, or give each its own accounting object.

**Set the limits for your files.** Configuration and manifest files can be larger
or more deeply nested than the defaults allow. Measure your largest real files,
then set `max_input_bytes`, `max_nodes`, `max_members`, `max_depth` and the string
limits to match, with some margin. Keep `max_work_units` at about
8 × `max_input_bytes`.

**When a reusable parser would help.** Keeping buffers allocated between calls only
pays off at very high parse rates, such as thousands of documents per second.
Services that parse a few dozen files at startup and occasionally afterwards don't
need it. The library offers no reusable parser object today. Adding one would be
a separate, additive decision, and nothing in the current design prevents it.

## Sizing for embedded targets

1. Set the limits to the largest documents you accept, not to the defaults.
2. Parse your largest real documents on the host, read the values you need, and
   then read `peak_bytes()`. Reading a number that needs scratch with the plain
   `as_double()` / `as_float()` can raise the peak above the parse alone (by
   about 200 bytes for a 300-digit number). Size your pool from that value plus
   margin, and set `max_owned_bytes` to the pool size.
3. Measure the time per work unit on your target once. Set `max_work_units` from
   the longest parse time you can allow. If you size it from the work your largest
   documents need, add some headroom: a scan that ends within 3 bytes of the limit
   fails with `resource_limit`.
4. Decide on `ADAPTIVE_JSON5_EISEL_LEMIRE` (default `ON`). It costs about 10 KB of
   read-only data for a power-of-five table. `OFF` saves that space; conversion
   results don't change, only how often reading a number needs scratch. See
   [embedded integration](embedded.md).

See also [embedded integration](embedded.md).

## Schema component limits (optional, ADR 0006)

The optional schema component (`ADAPTIVE_JSON5_BUILD_SCHEMA=ON`) has its own
limits. All are inclusive; exceeding one returns `schema_error_code::resource_limit`
with the `schema_limit_reason` of the same name.

| Field | Default | Counts |
| --- | --- | --- |
| `validation_budget::max_depth` | 512 | Evaluation frames on the explicit stack, and instance nesting in the pre-pass |
| `validation_budget::max_reference_steps` | 10,000 | `$ref` traversals per validation |
| `validation_budget::max_branch_evaluations` | 100,000 | Subschemas evaluated under allOf, anyOf, oneOf, not, if, then, else |
| `validation_budget::max_equality_steps` | 100,000 | Value pairs visited by exact equality |
| `validation_budget::max_errors` | 100 | Diagnostics kept in collect-all mode; reaching it sets `truncated()`, not an error |
| `validation_budget::max_work_steps` | 1,000,000 | Every evaluation step, pre-pass value and name comparison |
| `validation_budget::max_regex_steps` | 1,000,000 | Pattern matcher thread steps (`pattern`, `patternProperties`), and one unit per code unit of an asserted `format` value |
| `schema_compile_limits::max_schema_nodes` | 100,000 | Compiled nodes across all registered resources |
| `schema_compile_limits::max_compile_steps` | 1,000,000 | Keywords, members, key lookups, pointer steps and cycle checks; also the work limit of the meta-schema check of each resource |
| registry capacity | set by `schema_registry::create()` | Registered resources (`max_resources`) |

Storage: the registry parses into the caller's `accounted_storage`. Compilation
uses `compile_options::result_storage` for the compiled schema and
`scratch_storage` only while it runs. Validation uses
`validation_options::work_storage` for its stack (released before `validate()`
returns) and `report_storage` for the diagnostics the report owns. The
cancellation callback is polled once per evaluation step.

With `collect_annotations`, annotation records (one fixed-size record per annotated
schema node and instance value that passed) also live in `report_storage`; their number
is bounded by the evaluated frames and therefore by `max_work_steps`. The meta-schema
check of `compile_schema()` parses and compiles the embedded Draft-07 meta-schema in
`scratch_storage` (up to 1 MiB accounted) and releases it before returning.

### Schema accounting and reuse

| Storage | Holds | Released |
| --- | --- | --- |
| registry `accounted_storage` | Parsed schema documents (values, names, number spellings) | When the registry is destroyed; a failed `add()` keeps nothing and leaves the registry usable |
| `compile_options::result_storage` | The compiled schema: nodes, resolved `$ref` graph, compiled patterns, copied constants, the normalized base URI text of each resource (J5-064) | When the `compiled_schema` is destroyed; it does not refer to the registry or its input |
| `compile_options::scratch_storage` | Compiler work lists and the meta-schema check | Before `compile_schema()` returns, on success and failure |
| `validation_options::work_storage` | Frame stack, pre-pass and equality/regex scratch | Before `validate()` returns, on success and failure |
| `validation_options::report_storage` | Diagnostics and annotations | When the `validation_report` is destroyed |

A failed `compile_schema()` or `validate()` returns only an error: no partial compiled
schema or report is published, and the registry, the compiled schema and the storage
providers can be used again. An operational failure (`resource_limit`, `cancelled`,
`allocation_failure`) is returned as an error even after an assertion has already
failed in collect-all mode, so it is never confused with an invalid instance.
Validations of one compiled schema may run concurrently when each uses its own
work and report storage; registries and storage providers are not shared between
threads. Schema code does not read the process locale, environment or clocks.

### Depth of schemas

A schema document is limited by the parser limits of its registry (`max_depth`
512 by default), so registration rejects a deeper schema with `resource_limit`
before compilation starts. The meta-schema check during `compile_schema()` runs
without a depth limit of its own (`max_depth` is unlimited there); it is bounded by
the depth of the parsed schema and by `max_compile_steps`, which also caps its
references, branches, comparisons and regex work. A limit hit there is reported as
`max_compile_steps`.

Validation counts depth separately with `validation_budget::max_depth`. Each
nested subschema and instance level uses frames, so a schema nested to the full
parser depth compiles but needs a `max_depth` larger than the default 512 to be
validated; with the default it returns `resource_limit` with `max_depth`, not a verdict.

## CLI accounting (optional host tool)

`adaptive_json5_examples` takes one `resource_limits` from its options; the
`--max-input-bytes`, `--max-depth`, `--max-nodes`, `--max-members` and
`--max-string-units` options replace the matching default (positive decimal
counts only; 0, signs and overflowing values are usage errors, exit 2). The other
fields keep their parser defaults, including `max_owned_bytes`.

- `--max-input-bytes` bounds every instance and `--schema` file read, also the
  files a run manifest names. The manifest itself has a fixed bound. Each read
  uses a buffer of the applicable size from the CLI storage. An oversized instance
  or schema exits 2. Direct commands report "exceeds --max-input-bytes", and
  `run` reports a case-level `ERROR` with "input exceeds --max-input-bytes"
  or "schema input exceeds --max-input-bytes". JSON run reports carry the same
  message in the case's `error` field.
- The parse limits apply to every parsed document; exceeding one exits 2 with an
  "exceed(s) max_*" diagnostic. Equal to the limit is accepted.
- With `--schema`, the registry accounts up to 64 MiB, and compilation, work and
  report storage all use the CLI storage; schema budgets use their defaults.
- `inspect` allocates its walk stack as `(max_depth + 2)` frames up front.
- All storage is released before the command returns, also on allocation failure.

