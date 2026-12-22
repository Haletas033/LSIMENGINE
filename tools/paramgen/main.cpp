#include <fstream>
#include <sstream>
#include <string>

static void parseShader(const std::string& content, const std::string& dstPath) {
        size_t pcPos = content.find("layout(push_constant)");
        if (pcPos == std::string::npos) return;

        while (content[pcPos] != '{') ++pcPos; // Move to {
        ++pcPos; // Move out of {

        // Push constants loop
        // Format name:inputType:min:max
        std::ofstream dst(dstPath);
        if (!dst) return;

        while (content[pcPos] != '}') {
                // Skip until name
                while (std::isspace(content[pcPos])) ++pcPos; // Enter type
                while (!std::isspace(content[pcPos])) ++pcPos; // Exit type
                while (std::isspace(content[pcPos])) ++pcPos; // Enter name

                // Read name
                std::string name{};
                while (!std::isspace(content[pcPos]) && content[pcPos] != ';') {
                        name += content[pcPos++];
                }
                if (content[pcPos] == ';') ++pcPos;

                // Skip until params
                bool isComment = false;
                while (std::isspace(content[pcPos]) || content[pcPos] == '/') {
                        if (content[pcPos] == '/' && content[pcPos - 1] == '/') isComment = true;
                        ++pcPos;
                }

                // Check if there are params
                if (content[pcPos] != '@') {
                        if (!isComment) continue;
                        while (content[pcPos] != '\n') pcPos++; // Exit out of comment
                        continue;
                }
                ++pcPos; // Skip @

                // Param loop

                // Release name
                dst << name;

                // Enter type
                while (std::isspace(content[pcPos])) ++pcPos;

                // Read type
                std::string type{};
                while (!std::isspace(content[pcPos]) && content[pcPos] != '(') {
                        type += content[pcPos++];
                }

                // Release type
                dst << ':';
                dst << type;

                // Check for min, max
                if (content[pcPos] != '(') {
                        dst << '\n';
                        continue;
                }
                ++pcPos; // Skip over (

                // Read min
                std::string min{};
                while (!std::isspace(content[pcPos]) && content[pcPos] != ',') {
                        min += content[pcPos++];
                }
                if (content[pcPos] == ',') ++pcPos;

                // Release min
                dst << ':';
                dst << "min=";
                dst << min;

                // Skip whitespace
                while (std::isspace(content[pcPos])) ++pcPos;

                // Read max
                std::string max{};
                while (!std::isspace(content[pcPos]) && content[pcPos] != ')') {
                        max += content[pcPos++];
                }

                // Release max
                dst << ':';
                dst << "max=";
                dst << max;
                dst << '\n';

                ++pcPos; // Skip )
        }
}

int main(int argc, char** argv) {
        if (argc != 3) return -1;

        const std::string srcPath = argv[1];
        std::string dstPath = argv[2];

        std::ifstream src(srcPath);
        if (!src.is_open()) return -1;

        std::ostringstream srcBuffer;
        srcBuffer << src.rdbuf();

        parseShader(srcBuffer.str(), dstPath);

        return 0;
}
