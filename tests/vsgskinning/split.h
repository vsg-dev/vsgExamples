#pragma once

#include <vsg/all.h>

#include <cstdint>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

// Splits a binary glTF file into files with the meshes of one skin each, and one with the meshes without a skin.

namespace json
{
    // end of the value that starts at pos
    inline size_t skip(const std::string& text, size_t pos)
    {
        int depth = 0;
        bool quoted = false;
        for (; pos < text.size(); ++pos)
        {
            char c = text[pos];
            if (quoted)
            {
                if (c == '\\')
                    ++pos;
                else if (c == '"')
                    quoted = false;
            }
            else if (c == '"')
                quoted = true;
            else if (c == '{' || c == '[')
                ++depth;
            else if ((c == '}' || c == ']') && depth-- == 0)
                return pos;
            else if (c == ',' && depth == 0)
                return pos;
        }
        return pos;
    }

    inline std::string trim(const std::string& text)
    {
        auto begin = text.find_first_not_of(" \t\r\n");
        if (begin == std::string::npos) return {};
        return text.substr(begin, text.find_last_not_of(" \t\r\n") - begin + 1);
    }

    using Array = std::vector<std::string>;

    inline Array array(const std::string& text)
    {
        Array values;
        for (size_t pos = 1; pos < text.size();)
        {
            auto end = skip(text, pos);
            auto value = trim(text.substr(pos, end - pos));
            if (!value.empty()) values.push_back(value);
            pos = end + 1;
        }
        return values;
    }

    // the keys keep their quotes
    using Object = std::map<std::string, std::string>;

    inline Object object(const std::string& text)
    {
        Object members;
        for (auto& member : array(text))
        {
            auto colon = member.find('"', 1) + 1; // the keys of glTF don't have escaped quotes
            members[member.substr(0, colon)] = trim(member.substr(member.find(':', colon) + 1));
        }
        return members;
    }

    inline std::string write(const Array& values)
    {
        std::string text;
        for (auto& value : values) text += (text.empty() ? "" : ",") + value;
        return "[" + text + "]";
    }

    inline std::string write(const Object& members)
    {
        std::string text;
        for (auto& [key, value] : members) text += (text.empty() ? "" : ",") + key + ":" + value;
        return "{" + text + "}";
    }

    inline int number(const Object& members, const char* key)
    {
        auto itr = members.find(key);
        return itr != members.end() ? std::stoi(itr->second) : -1;
    }
} // namespace json

inline std::vector<std::string> splitGLB(const std::string& file)
{
    auto getUint = [&](size_t pos) {
        uint32_t value = 0;
        if (pos + sizeof(value) <= file.size()) std::memcpy(&value, file.data() + pos, sizeof(value));
        return value;
    };

    if (file.compare(0, 4, "glTF") != 0) throw vsg::Exception{"not a binary glTF file"};

    size_t jsonSize = getUint(12);
    auto binary = file.substr(20 + jsonSize);
    auto root = json::object(json::trim(file.substr(20, jsonSize)));

    std::vector<json::Object> nodes;
    for (auto& node : json::array(root["\"nodes\""])) nodes.push_back(json::object(node));
    auto skins = json::array(root["\"skins\""]);

    std::vector<int> parents(nodes.size(), -1);
    std::set<int> usedSkins; // -1 for the meshes without a skin
    for (size_t i = 0; i < nodes.size(); ++i)
    {
        if (auto itr = nodes[i].find("\"children\""); itr != nodes[i].end())
        {
            for (auto& child : json::array(itr->second)) parents[std::stoi(child)] = static_cast<int>(i);
        }
        if (nodes[i].count("\"mesh\"")) usedSkins.insert(json::number(nodes[i], "\"skin\""));
    }

    std::vector<std::string> files;
    for (int skin : usedSkins)
    {
        auto splitRoot = root;

        // nodes that place the meshes, joints and lights, the animation of the others isn't needed
        std::set<int> usedNodes;
        auto use = [&](int node) {
            for (; node >= 0; node = parents[node]) usedNodes.insert(node);
        };

        json::Array splitNodes;
        for (size_t i = 0; i < nodes.size(); ++i)
        {
            auto node = nodes[i];
            if (node.count("\"mesh\"") && json::number(node, "\"skin\"") == skin)
            {
                use(static_cast<int>(i));
                if (skin >= 0) node["\"skin\""] = "0";
            }
            else
            {
                node.erase("\"mesh\"");
                node.erase("\"skin\"");

                // the lights stay in the first file only
                if (!files.empty())
                    node.erase("\"extensions\"");
                else if (node.count("\"extensions\""))
                    use(static_cast<int>(i));
            }
            splitNodes.push_back(json::write(node));
        }
        splitRoot["\"nodes\""] = json::write(splitNodes);

        if (skin >= 0)
        {
            splitRoot["\"skins\""] = "[" + skins.at(skin) + "]";
            for (auto& joint : json::array(json::object(skins.at(skin))["\"joints\""])) use(std::stoi(joint));
        }
        else
        {
            splitRoot.erase("\"skins\"");
        }

        json::Array animations;
        for (auto& text : json::array(root["\"animations\""]))
        {
            auto animation = json::object(text);
            json::Array channels;
            for (auto& channel : json::array(animation["\"channels\""]))
            {
                if (usedNodes.count(json::number(json::object(json::object(channel)["\"target\""]), "\"node\""))) channels.push_back(channel);
            }
            if (channels.empty()) continue;
            animation["\"channels\""] = json::write(channels);
            animations.push_back(json::write(animation));
        }
        splitRoot["\"animations\""] = json::write(animations);
        if (animations.empty()) splitRoot.erase("\"animations\"");

        auto text = json::write(splitRoot);
        text.resize((text.size() + 3) & ~size_t(3), ' ');

        std::string result;
        auto addUint = [&](size_t value) {
            auto v = static_cast<uint32_t>(value);
            result.append(reinterpret_cast<const char*>(&v), sizeof(v));
        };
        result += "glTF";
        addUint(2);
        addUint(20 + text.size() + binary.size());
        addUint(text.size());
        result += "JSON" + text + binary;
        files.push_back(result);
    }
    return files;
}
