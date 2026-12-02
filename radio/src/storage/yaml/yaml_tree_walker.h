/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   opentx - https://github.com/opentx/opentx
 *   th9x - http://code.google.com/p/th9x
 *   er9x - http://code.google.com/p/er9x
 *   gruvin9x - http://code.google.com/p/gruvin9x
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#pragma once

#include <stdint.h>
#include "yaml_node.h"

struct YamlParserCalls;

#define FLAG_STATE_IDX_INVALID (1 << 0)
#define FLAG_STATE_ARRAY_ELMT  (1 << 1)

class YamlTreeWalker
{
    struct State {
        const YamlNode* node;
        uint32_t    bit_ofs;
        int8_t      attr_idx;
        uint16_t    elmts;
        uint8_t     flags;
        uint8_t*    data_override; // non-null for extern arrays

        inline uint32_t getOfs() {
            return bit_ofs + node->size * elmts;
        }
    };

    State   stack[NODE_STACK_DEPTH];
    uint8_t stack_level;
    uint8_t virt_level;
    uint8_t anon_union;

    // Set while generate() runs: writing must not grow extern arrays
    bool writing = false;

    uint8_t* data;

    // Get the effective data pointer for the current level.
    // Uses data_override from the nearest state that has one set,
    // or falls back to the global 'data' pointer.
    uint8_t* getData() {
        for (int i = stack_level; i < NODE_STACK_DEPTH; i++) {
            if (stack[i].data_override)
                return stack[i].data_override;
        }
        return data;
    }

    uint32_t getAttrOfs() { return stack[stack_level].bit_ofs; }
    uint32_t getLevelOfs() {
        if (hasParent()) {
            return stack[stack_level + 1].getOfs();
        }
        return 0;
    }

    const YamlNode* getParent() {
        if (hasParent())
            return stack[stack_level + 1].node;

        return nullptr;
    }
    
    void setNode(const YamlNode* node) { stack[stack_level].node = node; }
    void setAttrIdx(uint8_t idx) { stack[stack_level].attr_idx = idx; }

    void setAttrOfs(unsigned int ofs) { stack[stack_level].bit_ofs = ofs; }

    void incAttr() { stack[stack_level].attr_idx++; }
    void incElmts() { stack[stack_level].elmts++; }
    void setElmts(uint16_t idx) { stack[stack_level].elmts = idx; }

    inline bool isIdxInvalid() {
        return stack[stack_level].flags & FLAG_STATE_IDX_INVALID;
    }

    inline void setIdxInvalid(bool set) {
        if (set) stack[stack_level].flags |= FLAG_STATE_IDX_INVALID;
        else stack[stack_level].flags &= ~FLAG_STATE_IDX_INVALID;
    }

    inline bool isArrayElmt() {
        return stack[stack_level].flags & FLAG_STATE_ARRAY_ELMT;
    }

    inline bool isParentArrayElmt() {
        return (stack_level + 1 < NODE_STACK_DEPTH)
            && stack[stack_level + 1].flags & FLAG_STATE_ARRAY_ELMT;
    }

    inline void setArrayElmt(bool set) {
        if (set) stack[stack_level].flags |= FLAG_STATE_ARRAY_ELMT;
        else stack[stack_level].flags &= ~FLAG_STATE_ARRAY_ELMT;
    }

    bool empty() { return stack_level == NODE_STACK_DEPTH; }
    bool full()  { return stack_level == 0; }

    bool hasParent() { return stack_level < NODE_STACK_DEPTH -1; }
    
    // return true on success
    bool push();
    bool pop();
    
    // Rewind to the current node's first attribute
    // (and reset the bit offset)
    void rewind();
    void rebaseExternData(uint8_t* oldBase, uint32_t oldCapacity);

public:
    YamlTreeWalker();

    void reset(const YamlNode* node, uint8_t* data);

    int getLevel() {
        return NODE_STACK_DEPTH - stack_level
            + virt_level - anon_union;
    }
    
    const YamlNode* getNode() {
        return stack[stack_level].node;
    }

    const YamlNode* getAttr() {
        int8_t idx = stack[stack_level].attr_idx;
        if (idx >= 0) {
            const YamlNode* node = stack[stack_level].node;
            const YamlNode* child = (node->type == YDT_EXTERN_ARRAY)
                ? node->u._extern_array.child
                : node->u._array.child;
            return &child[idx];
        }
        return NULL;
    }

    uint16_t getElmts(uint8_t lvl = 0) {
        if (stack_level + lvl >= NODE_STACK_DEPTH)
            return 0;
        return stack[stack_level + lvl].elmts;
    }

    // Increment the cursor until a match is found or the end of
    // the current collection (node of type YDT_NONE) is reached.
    //
    // return true if a match has been found.
    bool findNode(const char* tag, uint8_t tag_len);

    // Get the current bit offset
    unsigned int getBitOffset();

    bool toParent();
    bool toChild();

    bool toNextElmt(bool grow = false);
    void toNextAttr();

    bool isElmtEmpty(uint8_t* data);

    void setAttrValue(const char* buf, uint16_t len);

    bool generate(yaml_writer_func wf, void* opaque);

    void dump_stack();

    static const YamlParserCalls* get_parser_calls();
};

// utils
uint32_t yaml_parse_enum(const struct YamlIdStr* choices, const char* val, uint8_t val_len);
const char* yaml_output_enum(int32_t i, const struct YamlIdStr* choices);
// exact=false (default) stops at the first NUL, matching the semantics
// needed for a fixed-capacity char[] field whose content is shorter than
// its declared max_len - the field is not necessarily NUL-padded so
// anything past the terminator has no meaning. exact=true writes the full
// max_len regardless of embedded NULs - use it when max_len already IS
// the true content length (e.g. a std::string's size()).
bool yaml_output_string(const char* str, uint32_t max_len, yaml_writer_func wf,
                        void* opaque, bool exact = false);
