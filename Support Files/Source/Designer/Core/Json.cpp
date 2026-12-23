#include "Core/Json.h"
#include "Core/Trace.h"
#include "Core/Text.h"
#include <yyjson.h>
#include <cmath>
#include <cstdio>

namespace fz {

static const Json kNull;

Json Json::Array() { Json j; j.type_ = Type::Array; return j; }
Json Json::Object() { Json j; j.type_ = Type::Object; return j; }

const Json& Json::operator[](size_t i) const { return (type_ == Type::Array && i < arr_.size()) ? arr_[i] : kNull; }

Json& Json::Push(Json v) {
    FZ_TRACE();
    if (type_ != Type::Array) { *this = Array(); }
    arr_.push_back(std::move(v));
    return arr_.back();
}

bool Json::Has(const std::string& k) const {
    FZ_TRACE();
    if (type_ != Type::Object) return false;
    for (auto& m : obj_) if (m.first == k) return true;
    return false;
}

const Json& Json::Get(const std::string& k) const {
    FZ_TRACE();
    if (type_ == Type::Object)
        for (auto& m : obj_) if (m.first == k) return m.second;
    return kNull;
}

Json& Json::Set(const std::string& k, Json v) {
    FZ_TRACE();
    if (type_ != Type::Object) *this = Object();
    for (auto& m : obj_) if (m.first == k) { m.second = std::move(v); return m.second; }
    obj_.emplace_back(k, std::move(v));
    return obj_.back().second;
}

void Json::Erase(const std::string& k) {
    FZ_TRACE();
    for (auto it = obj_.begin(); it != obj_.end(); ++it)
        if (it->first == k) { obj_.erase(it); return; }
}

static void Escape(std::string& out, const std::string& s) {
    FZ_TRACE();
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); out += b; }
            else out += (char)c;
        }
    }
    out += '"';
}

void Json::DumpTo(std::string& out, bool pretty, int indent) const {
    FZ_TRACE();
    auto nl = [&](int ind) { if (pretty) { out += '\n'; out.append((size_t)ind * 2, ' '); } };
    switch (type_) {
    case Type::Null: out += "null"; break;
    case Type::Bool: out += b_ ? "true" : "false"; break;
    case Type::Number:
        if (!std::isfinite(n_)) out += "0";
        else out += FormatNumber(n_, 6);
        break;
    case Type::String: Escape(out, s_); break;
    case Type::Array: {
        if (arr_.empty()) { out += "[]"; break; }
        // Short arrays of numbers stay on one line (point lists read better that way).
        bool flat = arr_.size() <= 8;
        for (auto& a : arr_) if (a.type_ == Type::Array || a.type_ == Type::Object || a.type_ == Type::String) flat = false;
        out += '[';
        for (size_t i = 0; i < arr_.size(); ++i) {
            if (i) out += flat ? ", " : ",";
            if (!flat) nl(indent + 1);
            arr_[i].DumpTo(out, pretty, indent + 1);
        }
        if (!flat) nl(indent);
        out += ']';
        break;
    }
    case Type::Object: {
        if (obj_.empty()) { out += "{}"; break; }
        out += '{';
        for (size_t i = 0; i < obj_.size(); ++i) {
            if (i) out += ',';
            nl(indent + 1);
            Escape(out, obj_[i].first);
            out += pretty ? ": " : ":";
            obj_[i].second.DumpTo(out, pretty, indent + 1);
        }
        nl(indent);
        out += '}';
        break;
    }
    }
}

std::string Json::Dump(bool pretty) const {
    FZ_TRACE();
    std::string out;
    DumpTo(out, pretty, 0);
    if (pretty) out += '\n';
    return out;
}

static Json FromYy(yyjson_val* v) {
    FZ_TRACE();
    switch (yyjson_get_type(v)) {
    case YYJSON_TYPE_BOOL: return Json(yyjson_get_bool(v));
    case YYJSON_TYPE_NUM: return Json(yyjson_get_num(v));
    case YYJSON_TYPE_STR: return Json(std::string(yyjson_get_str(v), yyjson_get_len(v)));
    case YYJSON_TYPE_ARR: {
        Json a = Json::Array();
        size_t i, n; yyjson_val* it;
        yyjson_arr_foreach(v, i, n, it) a.Push(FromYy(it));
        return a;
    }
    case YYJSON_TYPE_OBJ: {
        Json o = Json::Object();
        size_t i, n; yyjson_val *k, *val;
        yyjson_obj_foreach(v, i, n, k, val) o.Set(std::string(yyjson_get_str(k), yyjson_get_len(k)), FromYy(val));
        return o;
    }
    default: return Json();
    }
}

bool Json::Parse(const std::string& text, Json& out, std::string* error) {
    FZ_TRACE();
    yyjson_read_err err{};
    yyjson_doc* doc = yyjson_read_opts(const_cast<char*>(text.data()), text.size(),
                                       YYJSON_READ_ALLOW_TRAILING_COMMAS | YYJSON_READ_ALLOW_COMMENTS, nullptr, &err);
    if (!doc) {
        if (error) *error = std::string(err.msg ? err.msg : "invalid JSON") + " at byte " + std::to_string(err.pos);
        return false;
    }
    out = FromYy(yyjson_doc_get_root(doc));
    yyjson_doc_free(doc);
    return true;
}

} // namespace fz
