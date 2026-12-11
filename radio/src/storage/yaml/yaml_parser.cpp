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

#include <stdio.h>
#include <assert.h>
#include <string.h>

#include "yaml_parser.h"
#include "debug.h"

YamlParser::YamlParser()
{
}

void YamlParser::init(const YamlParserCalls* parser_calls, void* parser_ctx)
{
    indent = 0;
    level  = 0;
    memset(indents, 0, sizeof(indents));
    saved_state = 0;

    calls = parser_calls;
    ctx   = parser_ctx;
    reset();
    eof = false;
}

void YamlParser::reset()
{
    state = saved_state;
    if (state != ps_Dash) {
        indents[level] = indent;
        state = saved_state = ps_Indent;
    }
    indent = 0;
    scratch_buf.clear();
    node_found = false;
}

bool YamlParser::toChild()
{
    // Bound the tree depth: `level` indexes indents[MAX_DEPTH], so an
    // unchecked descent would write past the end of the array.
    if (level + 1 >= MAX_DEPTH) {
        TRACE_YAML("STOP (max depth)!\n");
        return false;
    }
    bool ret = calls->to_child(ctx);
    if (ret) level++;
    return ret;
}

bool YamlParser::toParent()
{
    if (!level)
        return false;
    
    bool ret = calls->to_parent(ctx);
    if (ret) level--;
    return ret;
}

uint8_t YamlParser::getLastIndent()
{
    return indents[level];
}

YamlParser::YamlResult
YamlParser::parse(const char* buffer, unsigned int size)
{
    const char* c   = buffer;
    const char* end = c + size;

    while(c < end) {

        switch(state) {

        case ps_Indent:
            if (*c == '-') {
                state = ps_Dash;
                ++indent;
                break;
            }
            // trap
        case ps_Dash:
            if (*c == ' ') { // skip space(s), should be only one??
                ++indent;
                break;
            }

            if (*c == '\r' || *c == '\n') {
                saved_state = state;
                state = ps_CRLF;
                continue;
            }

            if (indent < getLastIndent()) {
                // go up as many levels as necessary
                do {
                    if (!toParent()) {
                        TRACE_YAML("STOP (no parent)!\n");
                        return DONE_PARSING;
                    }
                } while (indent < getLastIndent());

                // attribute on same line as dash
                if (state == ps_Dash) {
                    if (!calls->to_next_elmt(ctx)) {
                        return DONE_PARSING;
                    }
                }
            }
            // go down one level
            else if (indent > getLastIndent()) {
                // TODO: check dash?
                if (!toChild()) {
                    TRACE_YAML("STOP (stack full)!\n");
                    return DONE_PARSING; // ERROR
                }
            }
            // same level, next element
            else if (state == ps_Dash || saved_state == ps_Dash) {
                // attribute on same line or next line as dash
                if (!calls->to_next_elmt(ctx)) {
                    return DONE_PARSING;
                }
            }

            state = ps_Attr;
            if (*c == '\"') {
                state = ps_AttrQuo;
                break;
            }
            scratch_buf += *c;
            break;

        case ps_AttrQuo:
            if (*c == '\"') {
                state = ps_Attr;
                break;
            }
            scratch_buf += *c;
            break;

        case ps_Attr:
            if (*c == '\"') {
                state = ps_AttrQuo;
                break;
            }
            if ((*c != ':') && (*c != '\r') && (*c != '\n'))
                scratch_buf += *c;
            // trap
        case ps_AttrSP:
            if (*c == '\r' || *c == '\n') {
                if (state == ps_Attr) {
                    // TODO: trim spaces at the end?
                    node_found = calls->find_node(ctx, scratch_buf.c_str(), scratch_buf.size());
                    if (!node_found) {
                        TRACE_YAML("YAML_PARSER: Could not find node '%s' (2)\n", scratch_buf.c_str());
                    }
                }
                saved_state = state;
                state = ps_CRLF;
                continue;
            }
            if (*c == ':') {
                if (state == ps_Attr) {
                    // TODO: trim spaces at the end?
                    node_found = calls->find_node(ctx, scratch_buf.c_str(), scratch_buf.size());
                    if (!node_found) {
                        TRACE_YAML("YAML_PARSER: Could not find node '%s' (3)\n", scratch_buf.c_str);
                    }
                }
                state = ps_Sep;
                break;
            }
            break;

        case ps_Sep:
            if (*c == ' ')
                break;
            if (*c == '\r' || *c == '\n'){
                saved_state = state;
                state = ps_CRLF;
                continue;
            }
            state = ps_Val;
            scratch_buf.clear();
            if (*c == '\"') {
                state = ps_ValQuo;
                break;
            }
            if (*c == '\\') {
                state = ps_ValEsc;
                break;
            }
            scratch_buf += *c;
            break;

        case ps_ValQuo:
            if (*c == '\"') {
                state = ps_Val;
                break;
            }
            if (*c == '\\') {
                state = ps_ValEsc1;
                break;
            }
            scratch_buf += *c;
            break;

        case ps_ValEsc1:
            // Match encodings generated by Companion YAML parser
            if (*c == 'b') { scratch_buf += '\b'; state = ps_ValQuo; break; }
            if (*c == 't') { scratch_buf += '\t'; state = ps_ValQuo; break; }
            if (*c == 'n') { scratch_buf += '\n'; state = ps_ValQuo; break; }
            if (*c == 'f') { scratch_buf += '\f'; state = ps_ValQuo; break; }
            if (*c == 'r') { scratch_buf += '\r'; state = ps_ValQuo; break; }
            if (*c == 'x') {
                state = ps_ValEsc2;
                break;
            }
            scratch_buf += *c;
            state = ps_ValQuo;
            break;

        case ps_ValEsc2:
            if (*c >= '0' && *c <= '9') {
                escHexVal = (*c - '0') << 4;
                state = ps_ValEsc3;
                break;
            }
            else {
              char ch = toupper((uint8_t)*c);
              if (ch >= 'A' && ch <= 'F') {
                escHexVal = (ch - 'A' + 10) << 4;
                state = ps_ValEsc3;
                break;
              }
            }
            TRACE_YAML("wrong hex digit '%c'",*c);
            return DONE_PARSING;

        case ps_ValEsc3:
            if (*c >= '0' && *c <= '9') {
                escHexVal |= (*c - '0');
                scratch_buf += escHexVal;
                state = ps_ValQuo;
                break;
            }
            else {
              char ch = toupper((uint8_t)*c);
              if (ch >= 'A' && ch <= 'F') {
                escHexVal |= (ch - 'A' + 10);
                scratch_buf += escHexVal;
                state = ps_ValQuo;
                break;
              }
            }
            TRACE_YAML("wrong hex digit '%c'",*c);
            return DONE_PARSING;
            
        case ps_Val:
            if (*c == '\r' || *c == '\n') {
                // set attribute
                if (node_found) {
                    calls->set_attr(ctx, scratch_buf.c_str(), scratch_buf.size());
                }
                saved_state = state;
                state = ps_CRLF;
                continue;
            }
            if (*c == '\\') {
                state = ps_ValEsc;
                break;
            }
            scratch_buf += *c;
            break;

        case ps_ValEsc:
            state = ps_Val;
            scratch_buf += *c;
            break;
                
        case ps_CRLF:
            // Skip blank lines
            while (c < end && (*c == '\r' || *c == '\n'))
                c += 1;
            // reset state at EOL (unless we have run out of buffer, in case EOL continues in next buffer)
            if (c < end)
                reset();
            continue;
        }

        c++;
    } // for each char

    if ((state == ps_Val) && eof && node_found) {
        calls->set_attr(ctx, scratch_buf.c_str(), scratch_buf.size());
    }

    return CONTINUE_PARSING;
}

