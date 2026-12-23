#ifndef OBJ_LOADER_H
#define OBJ_LOADER_H

#include "hittable_list.h"
#include "triangle.h"

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

// obj face tokens look like i, i/t, i/t/n or i//n. only the position index matters here
inline int obj_vertex_index(const std::string& token, int count) {
    int i = std::atoi(token.substr(0, token.find('/')).c_str());
    return i < 0 ? count + i : i - 1;   // negative counts back from the last vertex, positive starts at 1
}

// reads vertices and faces, ignores everything else (normals, uvs, groups, materials)
inline hittable_list load_obj(const std::string& path, shared_ptr<material> mat,
                              double scale = 1.0, const vec3& offset = vec3(0, 0, 0)) {
    hittable_list mesh;
    std::ifstream file(path);
    if (!file) {
        std::cerr << "can't open " << path << '\n';
        return mesh;
    }

    std::vector<point3> verts;
    int count = 0;
    std::string line;
    while (std::getline(file, line)) {
        std::istringstream in(line);
        std::string kind;
        in >> kind;

        if (kind == "v") {
            double x, y, z;
            if (in >> x >> y >> z) verts.push_back(point3(x, y, z) * scale + offset);
        } else if (kind == "f") {
            std::vector<int> idx;
            std::string token;
            while (in >> token) {
                int i = obj_vertex_index(token, (int)verts.size());
                if (i < 0 || i >= (int)verts.size()) { idx.clear(); break; }   // bad index, skip the face
                idx.push_back(i);
            }
            // fan from the first vertex turns any polygon into triangles
            for (size_t k = 1; k + 1 < idx.size(); k++) {
                mesh.add(make_shared<triangle>(verts[idx[0]], verts[idx[k]], verts[idx[k + 1]], mat));
                count++;
            }
        }
    }

    std::clog << "Triangles: " << count << '\n';
    return mesh;
}

#endif
