/**
 * -----------------------------------------------
 * generalized huffman compression algorithm.
 *
 * -----------------------------------------------
 */


#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <unordered_map>
#include <queue>
#include <memory>
#include <iomanip>

// Represents a node in the Huffman tree.
struct Node {
    unsigned char data;
    long long freq; // Use long long for frequency to handle large files
    Node *left, *right;

    Node(unsigned char data, long long freq) : data(data), freq(freq), left(nullptr), right(nullptr) {}
};

// Comparator for the priority queue to create a min-heap.
struct CompareNodes {
    bool operator()(Node* const n1, Node* const n2) const {
        return n1->freq > n2->freq;
    }
};

void printProgressBar(double progress) {
    const int barWidth = 70;
    std::cout << "[";
    int pos = barWidth * progress;
    for (int i = 0; i < barWidth; ++i) {
        if (i < pos) std::cout << "=";
        else if (i == pos) std::cout << ">";
        else std::cout << " ";
    }
    std::cout << "] " << std::fixed << std::setprecision(2) << progress * 100.0 << " %\r";
    std::cout.flush();
}

std::unordered_map<unsigned char, long long> buildFrequencyMap(const std::string& filename) {
    std::ifstream inputFile(filename, std::ios::binary);
    if (!inputFile.is_open()) {
        std::cerr << "Error: Cannot open file: " << filename << std::endl;
        std::cerr << "Ensure the 'inputs' folder exists and the file is inside it." << std::endl;
        return {};
    }

    std::unordered_map<unsigned char, long long> freqMap;
    unsigned char byte;
    while (inputFile.read(reinterpret_cast<char*>(&byte), 1)) {
        freqMap[byte]++;
    }
    return freqMap;
}

// Traverse the tree and generate Huffman codes.
void generateCodes(Node* root, const std::string& str, std::unordered_map<unsigned char, std::string>& huffmanCode) {
    if (!root) {
        return;
    }

    if (!root->left && !root->right) {
        huffmanCode[root->data] = str;
    }

    generateCodes(root->left, str + "0", huffmanCode);
    generateCodes(root->right, str + "1", huffmanCode);
}

// Delete the tree and free memory.
void cleanupTree(Node* root) {
    if (!root) {
        return;
    }
    cleanupTree(root->left);
    cleanupTree(root->right);
    delete root;
}

// Writes the encoded data to a file, including metadata.
void writeEncoded(Node* root, std::unordered_map<unsigned char, std::string>& huffmanCode, const std::string& inputFile, const std::string& encodedFile) {
    std::ofstream writeFile(encodedFile, std::ios::binary);
    std::ifstream readFile(inputFile, std::ios::binary);

    if(!writeFile.is_open() || !readFile.is_open()){
        std::cerr << "Error: Could not open files for read/write." << std::endl;
        std::cerr << "Input: " << inputFile << ", Output: " << encodedFile << std::endl;
        std::cerr << "Ensure the 'encoded' folder exists." << std::endl;
        return;
    }

    // WRITE METADATA
    // 1. Write the total number of characters (original file size) to the file header.
    // This tells the decoder when to stop.
    long long originalSize = root->freq;
    writeFile.write(reinterpret_cast<const char*>(&originalSize), sizeof(originalSize));

    readFile.seekg(0, std::ios::end);
    long long totalFileSize = readFile.tellg();
    readFile.seekg(0, std::ios::beg);
    long long bytesProcessed = 0;

    unsigned char byte;
    std::string bitBuffer;
    while(readFile.read(reinterpret_cast<char*>(&byte), 1)){
        bitBuffer += huffmanCode.at(byte);

        while(bitBuffer.size() >= 8) {
            unsigned char b = 0;
            for(int i=0;i<8;i++){
                b = (b << 1) | (bitBuffer[i] - '0');
            }
            writeFile.put(b);
            bitBuffer.erase(0, 8);
        }

        bytesProcessed++;
        if (bytesProcessed % 4096 == 0 || bytesProcessed == totalFileSize) {
            printProgressBar(static_cast<double>(bytesProcessed) / totalFileSize);
        }
    }

    if(!bitBuffer.empty()){
        while(bitBuffer.size() < 8) bitBuffer += '0';
        unsigned char b = 0;
        for(int i=0;i<8;i++) b = (b << 1) | (bitBuffer[i] - '0');
        writeFile.put(b);
    }

    std::cout << std::endl;

    writeFile.close();
    readFile.close();
}


// Decodes a file using the Huffman tree and metadata.
void decodeFile(Node* root, const std::string& encodedFileName, const std::string& decodedFileName) {
    if (!root) return;

    std::ifstream inputFile(encodedFileName, std::ios::binary);
    std::ofstream outputFile(decodedFileName, std::ios::binary);
    if (!inputFile.is_open() || !outputFile.is_open()) {
        std::cerr << "Error: Could not open files for read/write." << std::endl;
        std::cerr << "Input: " << encodedFileName << ", Output: " << decodedFileName << std::endl;
        std::cerr << "Ensure the 'outputs' and 'encoded' folders exist." << std::endl;
        return;
    }

    // READ METADATA
    long long originalSize = 0;
    inputFile.read(reinterpret_cast<char*>(&originalSize), sizeof(originalSize));
    if (originalSize == 0) {
        inputFile.close();
        outputFile.close();
        return;
    }

    inputFile.seekg(0, std::ios::end);
    long long totalFileSize = inputFile.tellg();
    inputFile.seekg(sizeof(originalSize), std::ios::beg);
    long long bytesProcessed = 0;

    Node* currentNode = root;
    unsigned char byte;
    long long decodedCharCount = 0;

    while (inputFile.read(reinterpret_cast<char*>(&byte), 1) && decodedCharCount < originalSize) {
        for (int i = 7; i >= 0; --i) {
            int bit = (byte >> i) & 1;
            currentNode = bit ? currentNode->right : currentNode->left;

            if (currentNode && !currentNode->left && !currentNode->right) {
                outputFile.put(currentNode->data);
                decodedCharCount++;
                currentNode = root;

                if (decodedCharCount == originalSize) {
                    break;
                }
            }
        }
        bytesProcessed++;
         if (bytesProcessed % 4096 == 0 || (bytesProcessed + sizeof(originalSize)) == totalFileSize) {
            printProgressBar(static_cast<double>(bytesProcessed) / (totalFileSize - sizeof(originalSize)));
        }
    }

    std::cout << std::endl;
    inputFile.close();
    outputFile.close();
}


void printStats(const std::unordered_map<unsigned char, std::string>& huffmanCode, const std::unordered_map<unsigned char, long long>& freqMap, const Node* root){
    std::cout << "\n-----------------------------------\n";
    std::cout << "(char) <frequency> x <bit length>";
    std::cout << "\n-----------------------------------\n";
    long long totalBits = 0;
    for(const auto& it : huffmanCode) {
        totalBits += freqMap.at(it.first) * it.second.length();
        if (isprint(it.first)) {
            std::cout << "'" << it.first << "'";
        } else {
            std::cout << "(" << static_cast<int>(it.first) << ")";
        }
        std::cout << "\t" << freqMap.at(it.first) << " x " << it.second.length() << std::endl;
    }
    std::cout << "------------------" << std::endl;
    std::cout << "Total bits in compressed data: " << totalBits << " (" << totalBits / 8.0 << " bytes)" << std::endl;
    std::cout << "Original size: " << root->freq << " bytes" << std::endl;
    if (root->freq > 0) {
        double compressionRatio = (static_cast<double>(totalBits) / 8.0) / root->freq;
        std::cout << "Compression Ratio: " << std::fixed << std::setprecision(2) << compressionRatio * 100.0 << "% of original size" << std::endl;
    }
}

// --- MAIN FUNCTION ---
int main() {
    std::string baseFilename;
    std::cout << "Ensure 'inputs', 'outputs', and 'encoded' folders exist." << std::endl;
    std::cout << "Place a file in the 'inputs' folder." << std::endl;
    std::cout << "Enter the filename to compress (e.g., sample.bmp): ";
    std::cin >> baseFilename;

    // --- Construct full file paths ---
    std::string inputPath = "inputs/" + baseFilename;
    std::string encodedPath = "encoded/" + baseFilename + ".huf";
    std::string decodedPath = "outputs/decoded-" + baseFilename;

    std::cout << "\nProcessing: " << inputPath << std::endl;
    
    std::unordered_map<unsigned char, long long> freqMap = buildFrequencyMap(inputPath);

    if (freqMap.empty()) {
        return 1;
    }

    std::priority_queue<Node*, std::vector<Node*>, CompareNodes> minHeap;

    for (auto const it : freqMap) {
        // minHeap.push(new Node(data, freq));
        minHeap.push(new Node(it.first, it.second));
    }

    Node* root = nullptr;

    if (minHeap.size() == 1) {
        Node* child = minHeap.top();
        minHeap.pop();
        root = new Node('$', child->freq);
        root->left = child;
    } else {
        while (minHeap.size() > 1) {
            Node* left = minHeap.top();
            minHeap.pop();

            Node* right = minHeap.top();
            minHeap.pop();

            Node* internalNode = new Node('$', left->freq + right->freq);
            internalNode->left = left;
            internalNode->right = right;

            minHeap.push(internalNode);
        }
    }

    root = minHeap.top();

    std::unordered_map<unsigned char, std::string> huffmanCode;
    generateCodes(root, "", huffmanCode);

    std::cout << "\n--- Huffman Codes Generated ---" << std::endl;

    std::cout << "\nEncoding file..." << std::endl;
    writeEncoded(root, huffmanCode, inputPath, encodedPath);

    std::cout << "Decoding file..." << std::endl;
    decodeFile(root, encodedPath, decodedPath);

    printStats(huffmanCode, freqMap, root);

    cleanupTree(root);

    return 0;
}