# 加壳加密器

加壳原型来自 [shell](https://git.woa.com/huahua/cshell)，本目录主要用于加密指定文件

## 加密算法

AES（高级加密标准）是一种对称加密算法，用于加密和解密数据。它支持多种工作模式，包括 ECB、CBC、CTR、OFB 和 GCM。
这些工作模式主要区别在于如何处理明文数据块和密文数据块之间的关系。下面是这些工作模式的区别及其优缺点：

1. ECB（电子密码本模式，Electronic Codebook）

- 区别：将明文数据分成固定大小的块，然后对每个块进行独立加密。同样的明文块会生成相同的密文块。
- 优点：简单，加密和解密过程快速。
- 缺点：不安全，因为相同的明文块会产生相同的密文块，容易受到模式攻击。

2. CBC（密码块链模式，Cipher Block Chaining）

- 区别：在加密每个明文块之前，将其与前一个密文块进行异或操作。需要一个初始向量（IV）作为第一个块的输入。
- 优点：安全性较高，因为相同的明文块加密后会产生不同的密文。
- 缺点：加密和解密过程相对较慢，因为每个块都依赖于前一个块的加密结果。

3. CTR（计数器模式，Counter）

- 区别：使用一个计数器作为输入，对计数器进行加密，然后将加密结果与明文块进行异或操作以生成密文。计数器在每个块的加密过程中递增。
- 优点：加密和解密过程快速，可以并行处理；可以实现随机访问。
- 缺点：计数器的管理和同步可能会导致安全问题。

4. OFB（输出反馈模式，Output Feedback）

- 区别：将前一个密文块的加密结果与明文块进行异或操作以生成密文。需要一个初始向量（IV）作为第一个块的输入。
- 优点：可以并行加密和解密，实现随机访问。
- 缺点：误差传播，即一个错误的密文块会导致多个明文块的解密错误。

5. GCM（Galois/Counter Mode）

- 区别：结合了 CTR 模式的加密方法和 Galios 域上的乘法运算来提供认证加密功能，即同时提供加密和数据完整性校验。
- 优点：高效，安全性高，支持并行处理，同时提供加密和数据完整性校验。
- 缺点：实现复杂度较高。

总结：

- ECB 模式简单但不安全，不推荐使用。
- CBC 模式安全性较高，但加解密速度较慢。
- CTR 和 OFB 模式允许并行处理和随机访问，但存在一定的安全风险。
- GCM 模式提供了高效的加密和数据完整性校验，是一种推荐的工作模式。

## 性能测试

- Device: Mac Mini M4 Pro
- CPU: 12 X 24 MHz
- Time Unit: ms
- Data: 32MB

### 加密

| Mode | 128bit | 192bit | 256bit |
| ---- | ------ | ------ | ------ |
| ECB  | 1.45   | 1.72   | 2.01   |
| CBC  | 10.5   | 12.4   | 14.6   |
| CTR  | 1.79   | 2.02   | 2.32   |
| OFB  | 15.8   | 17.8   | 21.1   |
| GCM  | 3.96   | 4.12   | 4.01   |

### 解密

| Mode | 128bit | 192bit | 256bit |
| ---- | ------ | ------ | ------ |
| ECB  | 1.50   | 1.83   | 2.16   |
| CBC  | 1.57   | 3.09   | 3.32   |
| CTR  | 1.95   | 2.03   | 2.34   |
| OFB  | 16.9   | 18.0   | 20.1   |
| GCM  | 4.06   | 4.08   | 4.13   |

## 密钥

默认采用 `aes-256-cbc`，密钥 `key` 和初始化向量 `iv` 由 `OpenSSL` 随机生成，`key`和`iv`保存在加密文件头，加密文件结构如下：

```
| signature(4B) | nid(4B) | key | iv | encrypted...
```

- `signature`: 固定为 `tole`，用于校验是否签名
- `nid`: OpenSSL 内部算法的数字指纹，用于指定具体的算法和模式 `cipher`，如：425 = AES-256-ECB
- `key`: 密钥，由 `cipher` 指定大小
- `iv`: 初始化向量，由 `cipher` 指定大小
- `encrypted`: 为实际密文

## 使用

### 集成在 cmake

```cmake
add_custom_command(
  OUTPUT ${<output-filepath>}
  COMMAND $<TARGET_FILE:${SHELLER_TARGET}> -i "$<TARGET_FILE:<target>>" -o "${<output-filepath>}"
  DEPENDS ${SHELLER_TARGET} <target>
  COMMENT "生成加密文件${<output-filepath>}"
  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
  VERBATIM COMMAND_EXPAND_LISTS
)
add_custom_target(<target>_encrypt_gen DEPENDS ${<output-filepath>})
```

### 单独使用

encipher -i path/to/input -o path/to/output
