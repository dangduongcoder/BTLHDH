# DigitKNN trên HaikuOS

DigitKNN là bài tập lớn môn Hệ điều hành về nhận diện chữ số viết tay từ **0 đến 9**. Dự án gồm hai ứng dụng desktop viết bằng **C++17 và Haiku Native API**. Cả hai dùng chung canvas, quy trình vector hóa ảnh và định dạng CSV. Thuật toán K-Nearest Neighbors (KNN) được cài trực tiếp trong C++.

| Ứng dụng | Chức năng |
| --- | --- |
| **DatasetCreator** | Vẽ và gán nhãn cho mẫu mới. Mở CSV cũ để xem ảnh, đổi nhãn, vẽ mẫu thay thế hoặc xóa mẫu. Lưu các thay đổi theo đợt. |
| **DigitRecognizer** | Nạp một CSV, nhận diện chữ số vừa vẽ và hiển thị dự đoán, phiếu bầu và danh sách các mẫu gần nhất. |

```text
DatasetCreator:   nét vẽ → vector hóa → lưu vector + nhãn vào CSV
DigitRecognizer:  nét vẽ → vector hóa → so với vector trong CSV → dự đoán
```

Hai ứng dụng dùng `BApplication` và `BWindow` để quản lý cửa sổ, `BView` và `BBitmap` cho canvas, `BMessage` cho sự kiện và `BFilePanel` để chọn file. Phần xử lý ảnh, CSV và KNN độc lập với giao diện Haiku. [Tài liệu Haiku Native API](https://api.haiku.nz/)

## Build và chạy

Biên dịch **trong HaikuOS** bằng GCC hỗ trợ C++17 và GNU Make. Hai ứng dụng liên kết với `libbe` và `libtracker`. Python 3 chỉ cần khi tạo CSV từ MNIST và script dùng thư viện chuẩn.

```sh
make
./DatasetCreator &
./DigitRecognizer &
```

Cả hai app mặc định dùng `digits.csv` trong thư mục làm việc hiện tại. Có thể truyền đường dẫn CSV làm đối số đầu tiên:

```sh
./DatasetCreator /boot/home/Desktop/digits.csv &
./DigitRecognizer /boot/home/Desktop/digits.csv &
```

Nếu dùng UTM với thư mục chia sẻ, có thể để mã nguồn trên Mac và build trong Haiku. Khi thư mục chia sẻ thiếu quyền ghi hoặc thực thi, sao chép thư mục dự án vào ổ Haiku trước khi chạy. Nếu dùng cùng thư mục build giữa macOS và Haiku, chạy `make clean` khi đổi hệ điều hành để tránh dùng nhầm tệp đối tượng.

### Chuyển tệp từ Windows hoặc macOS sang Haiku qua HTTP

Khi không dùng được thư mục chia sẻ, chạy HTTP server tạm trên máy chủ và tải một gói ZIP từ Terminal Haiku. Máy chủ và máy ảo cần truy cập được nhau qua mạng nội bộ.

**Trên máy chủ**, mở PowerShell (Windows) hoặc Terminal (macOS) tại thư mục gốc của repo. Nếu chưa có thư mục `haiku-transfer` bên cạnh repo, tạo nó bằng lệnh đầu tiên:

```sh
mkdir ../haiku-transfer
git archive --format=zip --output=../haiku-transfer/digitknn-source.zip HEAD
```

Gói ZIP chứa toàn bộ mã nguồn của commit hiện tại. Để chuyển cả thay đổi chưa commit, có thể chọn các tệp cần chuyển trong Explorer hoặc Finder, nén chúng thành `digitknn-source.zip` rồi đặt gói ZIP vào `haiku-transfer`. Đặt `Makefile` ở cấp gốc trong ZIP. Nếu cần chuyển CSV demo, chép riêng `mnist_demo.csv` vào cùng thư mục. [Tài liệu `git archive`](https://git-scm.com/docs/git-archive)

Lấy IPv4 nội bộ của máy chủ. Trên Windows, chạy `ipconfig` và tìm địa chỉ IPv4 của kết nối đang dùng. Trên macOS, xem trong **System Settings → Network** hoặc chạy `ipconfig getifaddr en0` nếu `en0` là thiết bị mạng đang kết nối.

Thay `192.168.1.20` bằng IPv4 vừa lấy, rồi chạy lệnh tương ứng **từ thư mục gốc repo** và giữ cửa sổ mở trong lúc tải.

Windows (PowerShell):

```powershell
py -3 -m http.server 8008 --bind 192.168.1.20 --directory ../haiku-transfer
```

macOS (Terminal):

```sh
python3 -m http.server 8008 --bind 192.168.1.20 --directory ../haiku-transfer
```

**Trên Haiku**, dùng cùng IP. Lệnh `curl` tải ZIP trong một lần, sau đó `unzip` khôi phục toàn bộ cây thư mục dự án vào một thư mục mới trên Desktop:

```sh
file_server=http://192.168.1.20:8008
haiku_project=$(mktemp -d "$HOME/Desktop/DigitKNN.XXXXXX")
cd "$haiku_project" &&
  curl -fL "$file_server/digitknn-source.zip" -o digitknn-source.zip &&
  unzip digitknn-source.zip &&
  make
```

Nếu Terminal thiếu `unzip`, mở file ZIP bằng [Expander của Haiku](https://i18n.haiku-os.org/userguide/data/export/docs/userguide/en/applications/expander.html), rồi chạy `make` trong thư mục đã giải nén. Nếu chỉ cần chuyển CSV demo, chạy lệnh dưới đây trong thư mục đích trên Haiku rồi mở file bằng **Open dataset…** trong DigitRecognizer.

```sh
curl -fL http://192.168.1.20:8008/mnist_demo.csv -o mnist_demo.csv
```

Có thể mở `http://192.168.1.20:8008/` trong WebPositive để xem danh sách tệp. Nếu không kết nối được, kiểm tra lại IP, cổng, kết nối mạng của VM và việc server còn chạy trên máy chủ. Nếu cổng `8008` đã được dùng, chọn cổng khác và đổi ở cả hai phía. Server HTTP tạm không có đăng nhập. Chỉ chạy trên mạng tin cậy và dừng bằng `Ctrl+C` trên máy chủ sau khi chuyển xong. [Tài liệu `http.server` của Python](https://docs.python.org/3/library/http.server.html#command-line-interface)

### Tạo hoặc sửa dataset

1. Để tạo mẫu mới, chọn **New sample label**, vẽ chữ số và bấm **Add Sample** hoặc `Enter`.
2. Để sửa dữ liệu hiện có, bấm **Open Dataset…**, chọn CSV rồi chọn một mẫu trong danh sách để xem ảnh đã vector hóa.
3. **Change Label** đổi nhãn đã chọn và giữ nguyên ảnh. **Replace Drawing** thay ảnh bằng nét vẽ mới và giữ nguyên nhãn. **Delete Sample** yêu cầu xác nhận trước khi xóa.
4. Bấm **Save Dataset** để ghi các thay đổi xuống file. Số mẫu theo nhãn và trạng thái **Unsaved changes** phản ánh bản đang chỉnh sửa trong bộ nhớ.

App ghi toàn bộ dataset vào file tạm trong cùng thư mục rồi thay file đích sau khi ghi thành công. Nếu nội dung CSV trên đĩa khác bản được mở hoặc lưu gần nhất, app báo xung đột và giữ bản đang chỉnh sửa trong bộ nhớ. Khi mở file khác hoặc đóng app, app hỏi lưu, bỏ thay đổi hoặc hủy thao tác. Nét còn trên canvas được hỏi riêng vì chưa được thêm hoặc áp dụng vào mẫu nào.

### Nhận diện chữ số

1. Dùng **Open dataset…** để chọn CSV. Bấm **Reload** sau khi lưu cập nhật trong DatasetCreator.
2. Vẽ một chữ số trên canvas. Chọn số hàng xóm `k`, khoảng cách, kiểu bỏ phiếu và cách biểu diễn pixel.
3. Bấm **Recognize**. App hiển thị chữ số dự đoán, số phiếu của nhãn đó trên tổng phiếu được tính, và khoảng cách tới từng hàng xóm theo thứ tự gần nhất.

Mặc định là `k = 5`, **Euclidean**, **Uniform** và **Grayscale**. Khi nạp dataset có ít mẫu hơn giá trị `k` hiện tại, app giảm `k` xuống số mẫu nếu giá trị nhập hợp lệ và dataset có ít nhất một mẫu. Để dự đoán, cần một nét vẽ, dataset có mẫu và số nguyên `1 ≤ k ≤ N`, với `N` là số mẫu.

## Cấu trúc dự án

| Tệp | Vai trò |
| --- | --- |
| [DatasetCreator.cpp](DatasetCreator.cpp) | Giao diện thu và sửa mẫu, ảnh xem trước, trạng thái lưu và hộp chọn CSV. |
| [DigitRecognizer.cpp](DigitRecognizer.cpp) | Giao diện nạp CSV, các tùy chọn KNN và kết quả nhận diện. |
| [DrawingView.h](DrawingView.h), [DrawingView.cpp](DrawingView.cpp) | Canvas 252 × 252 pixel, xử lý chuột, nội suy nét, xóa và chuyển nét vẽ sang phần vector hóa. |
| [DigitCore.h](DigitCore.h), [DigitCore.cpp](DigitCore.cpp) | Kiểu dữ liệu mẫu, chuẩn hóa ảnh, đọc và lưu CSV, phát hiện xung đột và tính KNN. |
| [AppControls.h](AppControls.h) | Hàm tạo menu chọn và đọc lựa chọn cho hai ứng dụng. |
| [Makefile](Makefile) | Build ứng dụng, chạy kiểm thử và dọn tệp sinh ra khi build. |
| [tests/DatasetCoreTest.cpp](tests/DatasetCoreTest.cpp) | Kiểm thử định dạng cũ, lưu theo đợt, CSV hỏng, file rỗng, xung đột và lỗi ghi. |
| [mnist_demo/convert_mnist.py](mnist_demo/convert_mnist.py) | Chọn mẫu MNIST cân bằng và xuất CSV đúng định dạng của app. |
| [examples/HaikuTest.cpp](examples/HaikuTest.cpp) | Ví dụ GUI Haiku ban đầu dùng để kiểm tra toolchain. Build riêng bằng `make HaikuTest`. |

## Định dạng CSV và dữ liệu demo

File **không có dòng tiêu đề**. Mỗi dòng có đúng **785 số nguyên**, gồm nhãn `0–9` và **784 giá trị pixel** `0–255`. Pixel được đọc từ trái sang phải, từ hàng trên xuống hàng dưới. Giá trị `0` là nền trắng, `255` là nét đen hoàn toàn. Các giá trị trung gian biểu diễn mức độ phủ của nét.

```text
nhãn,pixel_0,pixel_1,...,pixel_783
```

Dòng trên là sơ đồ định dạng. Khi tạo file thực tế, chỉ ghi số và dấu phẩy.

### Tạo CSV demo từ MNIST

Script lấy mặc định **50 mẫu cho mỗi chữ số**, tổng cộng **500 mẫu**, từ tập huấn luyện MNIST. Seed mặc định là `42` để tái tạo cùng tập con từ cùng đầu vào. Script chuẩn hóa lại mỗi ảnh bằng quy trình tương đương với `digits::Normalize`. CSV sinh ra và các tệp tải về được giữ ở máy cục bộ.

Chạy từ thư mục gốc dự án:

```sh
mkdir -p mnist_demo/raw
curl -fL https://storage.googleapis.com/cvdf-datasets/mnist/train-images-idx3-ubyte.gz \
  -o mnist_demo/raw/train-images-idx3-ubyte.gz
curl -fL https://storage.googleapis.com/cvdf-datasets/mnist/train-labels-idx1-ubyte.gz \
  -o mnist_demo/raw/train-labels-idx1-ubyte.gz
python3 mnist_demo/convert_mnist.py \
  mnist_demo/raw/train-images-idx3-ubyte.gz \
  mnist_demo/raw/train-labels-idx1-ubyte.gz
```

Mở `mnist_demo/mnist_demo.csv` trong app hoặc chạy `./DigitRecognizer mnist_demo/mnist_demo.csv` trong Haiku. Dùng `--per-digit`, `--seed` và `--output` để tạo tập con khác. Script yêu cầu tên đầu ra mới nếu file đã tồn tại, ví dụ `--output mnist_demo/another_demo.csv`.

Nguồn dữ liệu là **The MNIST Database of Handwritten Digits** của Yann LeCun, Corinna Cortes và Christopher J. C. Burges. [Bản lưu trữ và mô tả IDX của CVDF](https://github.com/cvdfoundation/mnist)

## Công thức triển khai

### 1. Vẽ nét trên canvas

Canvas có kích thước $252\times252$. Mảng ảnh đầu vào bắt đầu với mọi phần tử bằng 0. Giữa hai điểm chuột liên tiếp $P_0=(x_0,y_0)$ và $P_1=(x_1,y_1)$, app chặn tọa độ trong biên canvas và nội suy:

$$
n = \max\left(1,\left\lceil \max(|x_1-x_0|,|y_1-y_0|) \right\rceil\right),
\qquad P_j = P_0 + \frac{j}{n}(P_1-P_0),\quad j=0,\ldots,n.
$$

Tâm vẽ $(c_x,c_y)$ là tọa độ $P_j$ sau khi làm tròn. Mỗi điểm tô một đĩa bán kính 6 pixel. Pixel $(x,y)$ thỏa $(x-c_x)^2+(y-c_y)^2\le 6^2$ được gán mức nét 255 nếu nằm trong canvas. Khi hiển thị ảnh xem trước, độ sáng màn hình bằng $255-p$, với $p$ là mức nét đã lưu.

### 2. Tìm khung bao và chuẩn hóa kích thước

Gọi $I(x,y)$ là mức nét trên ảnh nguồn. Khung bao là hình chữ nhật nhỏ nhất chứa tập $B=\{(x,y)\mid I(x,y)>0\}$. Nếu $B$ rỗng, app bỏ qua mẫu. Lấy $x_{\min},x_{\max},y_{\min},y_{\max}$ từ $B$, rồi tính kích thước vùng cắt:

$$
W=x_{\max}-x_{\min}+1,\qquad H=y_{\max}-y_{\min}+1.
$$

Đưa vùng cắt vào khung $20\times20$ với cùng một hệ số theo hai chiều, sau đó căn giữa trên ảnh $28\times28$:

$$
\begin{aligned}
s &= \frac{20}{\max(W,H)},\\
W' &= \max(1,\operatorname{lround}(Ws)), &
H' &= \max(1,\operatorname{lround}(Hs)),\\
o_x &= \left\lfloor\frac{28-W'}{2}\right\rfloor, &
o_y &= \left\lfloor\frac{28-H'}{2}\right\rfloor.
\end{aligned}
$$

`lround` làm tròn đến số nguyên gần nhất, với trường hợp đúng nửa đơn vị làm tròn ra xa 0. Nếu phần đệm là số lẻ, phép chia lấy phần nguyên đặt pixel đệm dư ở bên phải hoặc bên dưới.

### 3. Lấy trung bình theo diện tích và trải phẳng vector

Mỗi ô $(u,v)$ của ảnh đã co giãn lấy giá trị từ một hình chữ nhật trong vùng cắt. Gọi $C(x,y)=I(x+x_{\min},y+y_{\min})$ là ảnh đã cắt. Biên hình chữ nhật tương ứng trong hệ tọa độ của $C$ là:

$$
L=\frac{uW}{W'},\quad R=\frac{(u+1)W}{W'},\quad
T=\frac{vH}{H'},\quad B_{\mathrm{edge}}=\frac{(v+1)H}{H'}.
$$

Với pixel nguồn $(x,y)$, các độ dài giao nhau là:

$$
a_x(x)=\max(0,\min(R,x+1)-\max(L,x)),\qquad
a_y(y)=\max(0,\min(B_{\mathrm{edge}},y+1)-\max(T,y)).
$$

Giá trị mới là trung bình có trọng số theo diện tích giao nhau:

$$
J(u,v)=\operatorname{lround}\left(
\frac{\sum_{x,y} C(x,y)\,a_x(x)\,a_y(y)}
{(R-L)(B_{\mathrm{edge}}-T)}
\right).
$$

Đặt $J(u,v)$ tại $(o_x+u,o_y+v)$ trong ảnh $P$ có kích thước $28\times28$. Các pixel còn lại bằng 0. Trải phẳng ảnh theo thứ tự hàng:

$$
p_{28y+x}=P(x,y),\qquad 0\le x,y<28,\qquad D=28\times28=784.
$$

Trong chế độ **Grayscale**, KNN dùng các giá trị gốc $p_i\in[0,255]$. Trong **Binary**, dùng cùng ngưỡng cho mẫu cần nhận diện và toàn bộ mẫu trong CSV:

$$
b_i=\mathbf{1}[p_i\ge128].
$$

### 4. Tính khoảng cách và chọn K hàng xóm

Gọi $q$ là vector cần dự đoán và $x_j$ là vector của mẫu thứ $j$, cùng dùng một chế độ pixel. Hai khoảng cách được hỗ trợ là:

$$
d_{\mathrm{E}}(q,x_j)=\sqrt{\sum_{i=0}^{D-1}(q_i-x_{j,i})^2},\qquad
d_{\mathrm{M}}(q,x_j)=\sum_{i=0}^{D-1}|q_i-x_{j,i}|.
$$

App tính khoảng cách đến mọi mẫu rồi dùng `std::partial_sort` để chọn $k$ mẫu gần nhất. Khi hai mẫu có cùng khoảng cách, mẫu xuất hiện trước trong CSV đứng trước. Với vector nhị phân, Manhattan đếm số pixel khác nhau và Euclidean lấy căn bậc hai của số đó, nên thứ tự hàng xóm giống nhau. Trọng số bỏ phiếu vẫn có thể khác.

### 5. Bỏ phiếu và xử lý hòa

Gọi $\mathcal{N}_k$ là nhóm $k$ hàng xóm, $y_j$ là nhãn và $d_j$ là khoảng cách của mẫu $j$.

| Chế độ | Mẫu được bỏ phiếu | Trọng số |
| --- | --- | --- |
| **Uniform** | Tất cả mẫu trong nhóm $\mathcal{N}_k$ | $w_j=1$ |
| **Distance-weighted** khi mọi khoảng cách dương | Tất cả mẫu trong nhóm $\mathcal{N}_k$ | $w_j=1/d_j$ |
| **Distance-weighted** khi có khoảng cách bằng 0 | Chỉ các mẫu có $d_j=0$ trong nhóm $\mathcal{N}_k$ | $w_j=1$ cho mỗi mẫu khớp |

Gọi $V$ là nhóm mẫu thực sự bỏ phiếu. Với mỗi nhãn $c\in\{0,\ldots,9\}$, app tính:

$$
S_c = \sum_{j\in V:\,y_j=c} w_j,\qquad
T_c = \sum_{j\in V:\,y_j=c} d_j,\qquad
n_c = \sum_{j\in V}\mathbf{1}[y_j=c].
$$

Chọn nhãn $c^*$ có $S_c$ lớn nhất. Nếu hòa điểm, chọn nhãn có tổng khoảng cách $T_c$ nhỏ hơn. Nếu vẫn hòa, chọn nhãn có giá trị số nhỏ hơn. Kết quả hiển thị $n_{c^*}/|V|$ phiếu. Với **Distance-weighted**, app hiển thị thêm phần trăm tổng trọng số của nhãn thắng:

$$
100\,\frac{S_{c^*}}{\sum_{c=0}^{9} S_c}\%.
$$

Đây là tỷ trọng phiếu trong các mẫu tham gia bỏ phiếu. Với $k=3$, nếu ba hàng xóm lần lượt là $(3,2)$, $(8,4)$, $(8,5)$ theo cặp (nhãn, khoảng cách), **Uniform** chọn 8 với 2 phiếu. **Distance-weighted** chọn 3 vì $1/2 > 1/4+1/5$, với khoảng 52,6% tổng trọng số.

### 6. Chi phí và giới hạn

Với $N$ mẫu và vector $D=784$ chiều, mỗi dự đoán mất $O(ND)$ để tính khoảng cách, khoảng $O(N\log(k+1))$ để lấy các hàng xóm đã sắp xếp, rồi $O(k)$ để bỏ phiếu. Dataset chiếm $O(ND)$ bộ nhớ và danh sách khoảng cách dùng thêm $O(N)$. KNN dùng trực tiếp các mẫu đã lưu, nên không có bước tối ưu tham số mô hình trước khi dự đoán.

Ứng dụng nhận diện từng chữ số một. Kết quả phụ thuộc vào cách vẽ và các mẫu trong CSV. Để đo độ chính xác, dùng tập kiểm thử riêng và giữ cố định tập đó khi so sánh $k$, khoảng cách, kiểu bỏ phiếu hoặc ngưỡng nhị phân.

## Kiểm thử

```sh
make check
```

Bài kiểm thử tạo CSV trong thư mục tạm và có thể chạy cả trên Haiku lẫn macOS với trình biên dịch C++17. Để kiểm tra giao diện trên Haiku, mở một bản sao CSV cũ, thêm hoặc sửa mẫu, lưu rồi mở lại. Tiếp theo dùng **Reload** trong DigitRecognizer, vẽ chữ số và kiểm tra phần dự đoán cùng danh sách hàng xóm.
