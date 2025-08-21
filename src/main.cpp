#include "../include/glad/glad.h"
#include "../include/GLFW/glfw3.h"
#include "../include/glm/glm.hpp"
#include "../include/glm/gtc/matrix_transform.hpp"
#include <iostream>

class Triangle{
public:
    glm::vec3 a;
    glm::vec3 b;
    glm::vec3 c;

    Triangle(glm::vec3 p1, glm::vec3 p2, glm::vec3 p3){
        a = p1;
        b = p2;
        c = p3;
    }

    Triangle() = default;

};

class Rectangle{
private:
    glm::vec3 topLeft;
    glm::vec3 bottomRight;
public:
    Triangle a;
    Triangle b;

    Rectangle(glm::vec3 topLeft, glm::vec3 bottomRight) {
        this->topLeft = topLeft;
        this->bottomRight = bottomRight;
        glm::vec3 topRight(bottomRight.x, topLeft.y, topLeft.z);
        glm::vec3 bottomLeft(topLeft.x, bottomRight.y, bottomRight.z);

        a = Triangle(topLeft, bottomLeft, topRight);
        b = Triangle(bottomLeft, bottomRight, topRight);
    }

    glm::vec3 getTopLeft(){
        return topLeft;
    }

    glm::vec3 getBottomRight(){
        return bottomRight;
    }

};

class Asteroid{
public:
    //x, z, height
    std::vector<glm::vec3> spikes;
    std::vector<float> spikeHeights;

    glm::vec3 topLeft;
    glm::vec4 colour;
    float length;
    float width;

    Asteroid(glm::vec3 topLeft, glm::vec4 colour, float length, float width){
        this->topLeft = topLeft;
        this->colour = colour;
        this->length = length;
        this->width = width;

        for (int i = 0; i < 30; i++){
            int spikeGenChance = rand() % 3;
            if (spikeGenChance == 1){
                float xPos = topLeft.x + (static_cast<float>(rand()) / RAND_MAX) * width;
                float zPos = topLeft.z + (static_cast<float>(rand()) / RAND_MAX) * length;

                float height = 1 + (rand() % 6);
                glm::vec3 centre(xPos, topLeft.y + height, zPos);

                spikes.push_back(centre);
                spikeHeights.push_back(height);
            }
        }
    }
};

const unsigned int WINDOW_WIDTH = 1200;
const unsigned int WINDOW_HEIGHT = 900;
bool isPaused = false;
bool escPressedLastFrame = false;
const char* vertexShaderSource = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;

out vec3 FragPos;
out vec3 Normal;

uniform mat4 projection;
uniform mat4 view;

void main() {
    FragPos = aPos;
    Normal = aNormal;
    gl_Position = projection * view * vec4(aPos, 1.0);
}
)";
const char* fragmentShaderSource = R"(
#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;

uniform vec4 uColor;
uniform vec3 lightPos;
uniform vec3 viewPos; // camera position

void main() {
    // Ambient
    vec3 ambient = 0.2 * uColor.rgb;

    // Diffuse
    vec3 norm = normalize(Normal);
    vec3 lightDir = normalize(lightPos - FragPos);
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * uColor.rgb;

    // Specular
    vec3 viewDir = normalize(viewPos - FragPos);
    vec3 reflectDir = reflect(-lightDir, norm);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32);
    vec3 specular = spec * vec3(1.0);

    vec3 result = ambient + diffuse + specular;
    FragColor = vec4(result, 1.0);
}
)";
const char* backgroundVertexShader = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
out vec2 uv;

void main() {
    uv = aPos.xy * 0.5 + 0.5; // convert from [-1,1] to [0,1]
    gl_Position = vec4(aPos, 1.0);
}
)";
const char* backgroundFragmentShader = R"(
#version 330 core
out vec4 FragColor;
in vec2 uv;

void main() {
    vec3 topColor = vec3(0.0, 0.1, 0.3); // deep space blue
    vec3 bottomColor = vec3(0.0, 0.0, 0.0); // black
    vec3 color = mix(bottomColor, topColor, uv.y);
    FragColor = vec4(color, 1.0);
}
)";
const char* uiVertexShaderSource = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
void main() {
    gl_Position = vec4(aPos, 1.0);
}
)";
const char* uiFragmentShaderSource = R"(
#version 330 core
out vec4 FragColor;
uniform vec4 uColor;
void main() {
    FragColor = uColor;
}
)";

//material constants
const glm::vec4 STONE_COLOUR(0.412, 0.412, 0.412, 1);
const glm::vec4 MOSS_COLOUR(0, 0.678, 0.192, 1);
const glm::vec4 MAGMA_COLOUR(1, 0.369, 0.133, 1);
const glm::vec4 ICE_COLOUR(0, 0.91, 1, 1);


//physics stuff
bool allowedToJump = false;
bool jumping = false;
const float playerHeight = 3;
const float playerSpeed = 0.20f;
const float regularGravity = 0.20f;
float gravityForce = 0.20f;
std::vector<Rectangle> surfaces;

//game world
std::vector<Asteroid> asteroids;

//camera variables
glm::vec3 cameraPos = glm::vec3(0.0f, 0.0f, 3.0f);
glm::vec3 cameraFront = glm::vec3(0.0f, 0.0f, -1.0f);
glm::vec3 cameraUp = glm::vec3(0.0f, 1.0f, 0.0f);
float lastX = WINDOW_WIDTH / 2.0f;
float lastY = WINDOW_HEIGHT / 2.0f;
bool firstMouse = true;
float yaw = -90.0f;
float pitch = 0.0f;
float sensitivity = 0.1f;

unsigned int createShaderProgram() {
    unsigned int vertexShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertexShader, 1, &vertexShaderSource, nullptr);
    glCompileShader(vertexShader);

    unsigned int fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragmentShader, 1, &fragmentShaderSource, nullptr);
    glCompileShader(fragmentShader);

    unsigned int shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram, vertexShader);
    glAttachShader(shaderProgram, fragmentShader);
    glLinkProgram(shaderProgram);

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    return shaderProgram;
}

//mouse movement
void mouseInput(GLFWwindow* window, double xpos, double ypos) {
    if (firstMouse) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xOffset = xpos - lastX;
    float yOffset = lastY - ypos;
    lastX = xpos;
    lastY = ypos;

    xOffset *= sensitivity;
    yOffset *= sensitivity;

    yaw   += xOffset;
    pitch += yOffset;

    if (pitch > 89.0f)
        pitch = 89.0f;
    if (pitch < -89.0f)
        pitch = -89.0f;

    glm::vec3 direction;
    direction.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    direction.y = sin(glm::radians(pitch));
    direction.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
    cameraFront = glm::normalize(direction);
}

//resize
void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
}

//background shader program
unsigned int createBackgroundShaderProgram() {
    unsigned int vertexShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertexShader, 1, &backgroundVertexShader, nullptr);
    glCompileShader(vertexShader);

    unsigned int fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragmentShader, 1, &backgroundFragmentShader, nullptr);
    glCompileShader(fragmentShader);

    unsigned int shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram, vertexShader);
    glAttachShader(shaderProgram, fragmentShader);
    glLinkProgram(shaderProgram);

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    return shaderProgram;
}

unsigned int createUIShaderProgram() {
    unsigned int vertexShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertexShader, 1, &uiVertexShaderSource, nullptr);
    glCompileShader(vertexShader);

    unsigned int fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragmentShader, 1, &uiFragmentShaderSource, nullptr);
    glCompileShader(fragmentShader);

    unsigned int shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram, vertexShader);
    glAttachShader(shaderProgram, fragmentShader);
    glLinkProgram(shaderProgram);

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    return shaderProgram;
}


//input
void keyboardInput(GLFWwindow* window) {
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        cameraPos += playerSpeed * cameraFront;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        cameraPos -= playerSpeed * cameraFront;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        cameraPos -= glm::normalize(glm::cross(cameraFront, cameraUp)) * playerSpeed;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        cameraPos += glm::normalize(glm::cross(cameraFront, cameraUp)) * playerSpeed;
    if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS){
        if (allowedToJump && !jumping){
            gravityForce *= -2;
            allowedToJump = false;
            jumping = true;
        }
    }

    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS && !escPressedLastFrame) {
        isPaused = !isPaused;
        escPressedLastFrame = true;
    }
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_RELEASE) {
        escPressedLastFrame = false;
    }
}

//gravity
void computeGravity(){
    for (int i = 0; i < surfaces.size(); i++){
        Rectangle surface = surfaces.at(i);
        float toleratedMin = surface.getTopLeft().y - gravityForce;
        float toleratedMax = surface.getTopLeft().y + gravityForce;

        if (cameraPos.x > surface.getTopLeft().x && cameraPos.x < surface.getBottomRight().x &&
            cameraPos.z > surface.getTopLeft().z && cameraPos.z < surface.getBottomRight().z &&
            gravityForce > 0 &&
            (cameraPos.y - playerHeight) < toleratedMax && (cameraPos.y - playerHeight) > toleratedMin){
            //lock y to the surface
            cameraPos.y = surface.getTopLeft().y + playerHeight;
            allowedToJump = true;
            return;
        }
    }
    allowedToJump = false;
    cameraPos.y -= gravityForce;
}

void calculateJump(){
    if (jumping){
        gravityForce += 0.005f;
        if (gravityForce >= regularGravity){
            gravityForce = regularGravity;
            jumping = false;
        }
    }
}

void drawTriangle(Triangle toDraw, unsigned int shaderProgram, glm::vec4 color) {
    float vertices[] = {
            toDraw.a.x, toDraw.a.y, toDraw.a.z, 0.0f, 1.0f, 0.0f,
            toDraw.b.x, toDraw.b.y, toDraw.b.z, 0.0f, 1.0f, 0.0f,
            toDraw.c.x, toDraw.c.y, toDraw.c.z, 0.0f, 1.0f, 0.0f
    };
    unsigned int VAO, VBO;

    int colorLoc = glGetUniformLocation(shaderProgram, "uColor");
    glUniform4f(colorLoc, color.r, color.g, color.b, color.a);

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glUseProgram(shaderProgram);

    //light position
    glm::vec3 lightPos = glm::vec3(0.0f, 100.0f, 0.0f); // above the scene
    glUniform3fv(glGetUniformLocation(shaderProgram, "lightPos"), 1, &lightPos[0]);

    //view position
    glUniform3fv(glGetUniformLocation(shaderProgram, "viewPos"), 1, &cameraPos[0]);

    glDrawArrays(GL_TRIANGLES, 0, 3);

    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
}

void drawRectangle(Rectangle toDraw, unsigned int shaderProgram, glm::vec4 colour){
    drawTriangle(toDraw.a, shaderProgram, colour);
    drawTriangle(toDraw.b, shaderProgram, colour);
}


void drawSpike(unsigned int shaderProgram, glm::vec3 centre, float height, glm::vec4 colour){
    const float HALF_SPIKE_WIDTH = 2.0f;

    Triangle face1(centre,
                   glm::vec3(centre.x - HALF_SPIKE_WIDTH, centre.y - height, centre.z -
                   HALF_SPIKE_WIDTH),
                   glm::vec3(centre.x + HALF_SPIKE_WIDTH, centre.y - height, centre.z -
                   HALF_SPIKE_WIDTH));

    Triangle face2(centre,
                   glm::vec3(centre.x + HALF_SPIKE_WIDTH, centre.y - height,
                             centre.z - HALF_SPIKE_WIDTH),
                   glm::vec3(centre.x + HALF_SPIKE_WIDTH, centre.y - height, centre.z +
                   HALF_SPIKE_WIDTH));

    Triangle face3(centre,
                   glm::vec3(centre.x + HALF_SPIKE_WIDTH, centre.y - height,
                             centre.z + HALF_SPIKE_WIDTH),
                   glm::vec3(centre.x - HALF_SPIKE_WIDTH, centre.y - height, centre.z +
                   HALF_SPIKE_WIDTH));
    Triangle face4(centre,
                   glm::vec3(centre.x - HALF_SPIKE_WIDTH, centre.y - height,
                             centre.z + HALF_SPIKE_WIDTH),
                   glm::vec3(centre.x - HALF_SPIKE_WIDTH, centre.y - height, centre.z -
                   HALF_SPIKE_WIDTH));

    drawTriangle(face1, shaderProgram, colour);
    drawTriangle(face2, shaderProgram, colour);
    drawTriangle(face3, shaderProgram, colour);
    drawTriangle(face4, shaderProgram, colour);

}

void drawAsteroid(unsigned int shaderProgram, glm::vec3 topLeft, glm::vec4 colour,
                  float length, float width, std::vector<glm::vec3> spikes,
                  std::vector<float> spikeHeights){

    //top
    Rectangle surface(topLeft, glm::vec3(topLeft.x + width, topLeft.y, topLeft.z + length));
    drawRectangle(surface, shaderProgram, colour);

    //midpoint
    const glm::vec3 midpoint(topLeft.x + 50, topLeft.y - 100, topLeft.z + 50);

    Triangle face1(glm::vec3(topLeft.x, topLeft.y, topLeft.z),
                   glm::vec3(topLeft.x + width, topLeft.y, topLeft.z),
                   midpoint);

    Triangle face2(glm::vec3(topLeft.x, topLeft.y, topLeft.z + length),
                   glm::vec3(topLeft.x, topLeft.y, topLeft.z),
                   midpoint);

    Triangle face3(glm::vec3(topLeft.x + width, topLeft.y, topLeft.z + length),
                   glm::vec3(topLeft.x, topLeft.y, topLeft.z + length),
                   midpoint);

    Triangle face4(glm::vec3(topLeft.x + width, topLeft.y, topLeft.z + length),
                   glm::vec3(topLeft.x + width, topLeft.y, topLeft.z),
                   midpoint);

    glm::vec4 shady(colour.r - 0.25, colour.g - 0.25, colour.b - 0.25, colour.a);

    drawTriangle(face1, shaderProgram, shady);
    drawTriangle(face2, shaderProgram, shady);
    drawTriangle(face3, shaderProgram, shady);
    drawTriangle(face4, shaderProgram, shady);

    //spikes
    for (int i = 0; i < spikes.size(); i++){
        drawSpike(shaderProgram, spikes[i], spikeHeights[i], shady);
    }

    surfaces.push_back(surface);
}

void generateChunk(glm::vec3 centre, unsigned int shaderProgram){
    //init platform
    drawAsteroid(shaderProgram, glm::vec3(-50, -5.0f, -50), STONE_COLOUR, 100, 100,
                 std::vector<glm::vec3>{}, std::vector<float>{});
    Asteroid starterAsteroid(glm::vec3(-50, -5.0f, -50), STONE_COLOUR, 100, 100);
    asteroids.push_back(starterAsteroid);

    float startX = centre.x - 1000;
    float startZ = centre.z - 1000;
    float startY = centre.y - 5;

    float zIndex = startZ;
    float yIndex = startY;

    while (zIndex < centre.z + 1000) {
        float xIndex = startX;

        while (xIndex < centre.x + 1000) {
            float randomWidth = (float)(75 + (rand() % 101));
            float randomLength = (float)(75 + (rand() % 101));
            float randomHeightIncrement = (float)(-25 + (rand() % 26));

            yIndex += randomHeightIncrement;

            int colourChoice = (rand() % 4);
            glm::vec4 material;

            switch (colourChoice) {
                case 0:
                    material = STONE_COLOUR;
                    break;
                case 1:
                    material = MOSS_COLOUR;
                    break;
                case 2:
                    material = MAGMA_COLOUR;
                    break;
                case 3:
                    material = ICE_COLOUR;
                    break;
                default:
                    material = STONE_COLOUR;
                    break;
            }

            Asteroid asteroid(glm::vec3(xIndex, yIndex, zIndex),
                              material, randomWidth, randomLength);
            asteroids.push_back(asteroid);

            xIndex += randomWidth + 50;
            yIndex = -5;
        }
        zIndex += 175;
    }
}

void renderWorld(unsigned int shaderProgram){
    //render all asteroids
    for (int i = 0; i < asteroids.size(); i++){
        drawAsteroid(shaderProgram, asteroids[i].topLeft, asteroids[i].colour,
                     asteroids[i].length, asteroids[i].width, asteroids[i].spikes,
                     asteroids[i].spikeHeights);
    }
}

void renderPauseMenu(unsigned int shaderProgram) {
    // Simple translucent rectangle in front of everything
    glm::vec4 pauseOverlayColor(0.0f, 0.0f, 0.0f, 0.5f); // translucent black

    // Draw a 2D quad in NDC [-1, 1] space over screen
    float overlayVertices[] = {
            -0.5f,  0.3f, 0.0f,
            -0.5f, -0.3f, 0.0f,
            0.5f, -0.3f, 0.0f,

            -0.5f,  0.3f, 0.0f,
            0.5f, -0.3f, 0.0f,
            0.5f,  0.3f, 0.0f,
    };

    unsigned int VAO, VBO;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(overlayVertices), overlayVertices, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glDisable(GL_DEPTH_TEST); // Pause screen should overlay everything
    glUseProgram(shaderProgram);
    int colorLoc = glGetUniformLocation(shaderProgram, "uColor");
    glUniform4f(colorLoc, pauseOverlayColor.r, pauseOverlayColor.g, pauseOverlayColor.b, pauseOverlayColor.a);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glEnable(GL_DEPTH_TEST); // Re-enable for rest of rendering

    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
}


int main() {
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    //generate window
    GLFWmonitor* primary = glfwGetPrimaryMonitor();
    const GLFWvidmode* mode = glfwGetVideoMode(primary);
    int screenWidth = mode->width;
    int screenHeight = mode->height;
    GLFWwindow* window = glfwCreateWindow(screenWidth, screenHeight, "Asteroid Game", nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);

    //set up mouse control
    glfwSetCursorPosCallback(window, mouseInput);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    //allow resize
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

    //glad init
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    glDisable(GL_CULL_FACE);
    unsigned int shaderProgram = createShaderProgram();

    //basic initial chunk
    generateChunk(cameraPos, shaderProgram);

    //background setup
    float backgroundVertices[] = {
            -1.0f,  1.0f, 0.0f,
            -1.0f, -1.0f, 0.0f,
            1.0f, -1.0f, 0.0f,

            -1.0f,  1.0f, 0.0f,
            1.0f, -1.0f, 0.0f,
            1.0f,  1.0f, 0.0f
    };

    unsigned int backgroundShaderProgram = createBackgroundShaderProgram();
    unsigned int backgroundVAO, backgroundVBO;

    glGenVertexArrays(1, &backgroundVAO);
    glGenBuffers(1, &backgroundVBO);
    glBindVertexArray(backgroundVAO);

    glBindBuffer(GL_ARRAY_BUFFER, backgroundVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(backgroundVertices), backgroundVertices, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    const float crossSize = 0.025f; // previously 0.05f
    const float lineWidth = 0.0025f; // previously 0.005f

    float crosshairVertices[] = {
            // vertical bar
            -lineWidth,  crossSize, 0.0f,
            -lineWidth, -crossSize, 0.0f,
            lineWidth, -crossSize, 0.0f,

            -lineWidth,  crossSize, 0.0f,
            lineWidth, -crossSize, 0.0f,
            lineWidth,  crossSize, 0.0f,

            // horizontal bar
            -crossSize,  lineWidth, 0.0f,
            -crossSize, -lineWidth, 0.0f,
            crossSize, -lineWidth, 0.0f,

            -crossSize,  lineWidth, 0.0f,
            crossSize, -lineWidth, 0.0f,
            crossSize,  lineWidth, 0.0f
    };


    unsigned int crosshairVAO, crosshairVBO, uiShaderProgram;
    glGenVertexArrays(1, &crosshairVAO);
    glGenBuffers(1, &crosshairVBO);
    glBindVertexArray(crosshairVAO);

    glBindBuffer(GL_ARRAY_BUFFER, crosshairVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(crosshairVertices), crosshairVertices, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);

    uiShaderProgram = createUIShaderProgram();


    //render loop
    while (!glfwWindowShouldClose(window)) {
        surfaces.empty();
        keyboardInput(window);

        const glm::vec4 bg(0, 0, 0.431, 1);
        glClearColor(bg.r, bg.g, bg.b, bg.a);
        glEnable(GL_DEPTH_TEST);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        //draw background
        glDepthMask(GL_FALSE);
        glUseProgram(backgroundShaderProgram);
        glBindVertexArray(backgroundVAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glDepthMask(GL_TRUE);

        glUseProgram(shaderProgram);

        //camera
        glm::mat4 projection = glm::perspective(glm::radians(45.0f), (float) WINDOW_WIDTH / (float) WINDOW_HEIGHT, 0.1f,
                                                500.0f);
        glm::mat4 view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "view"), 1, GL_FALSE, &view[0][0]);
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "projection"), 1, GL_FALSE, &projection[0][0]);

        if (!isPaused) {
            renderWorld(shaderProgram);
            computeGravity();
            calculateJump();
        } else {
            renderPauseMenu(shaderProgram);
        }

        glUseProgram(uiShaderProgram);
        glBindVertexArray(crosshairVAO);

        int colorLoc = glGetUniformLocation(uiShaderProgram, "uColor");
        glUniform4f(colorLoc, 1.0f, 1.0f, 1.0f, 1.0f); // white

        glDisable(GL_DEPTH_TEST); // draw on top
        glDrawArrays(GL_TRIANGLES, 0, 12);
        glEnable(GL_DEPTH_TEST);


        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}