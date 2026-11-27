import socket
import struct
import flatbuffers
from ControlPanelProtocol import Command, Data, PanelInfoRequest, PanelInfoReply

def recv_exact(sock: socket.socket, num_bytes: int) -> bytes:
    chunks = bytearray()
    while len(chunks) < num_bytes:
        chunk = sock.recv(num_bytes - len(chunks))
        if not chunk:
            raise ConnectionError("Socket connection closed unexpectedly.")
        chunks.extend(chunk)
    return bytes(chunks)

def recv_flatbuffer(sock: socket.socket) -> bytes:
    header = recv_exact(sock, 4)
    (msg_length,) = struct.unpack('<I', header)
    return recv_exact(sock, msg_length)


def build_panel_info_request() -> bytearray:
    builder = flatbuffers.Builder(16)

    PanelInfoRequest.Start(builder)
    data = PanelInfoRequest.End(builder)

    Command.Start(builder)
    Command.AddDataType(builder, Data.Data().PanelInfoRequest)
    Command.AddData(builder, data)
    command = Command.End(builder)

    builder.FinishSizePrefixed(command)
    return builder.Output()

def run_client(host: str = "192.168.3.1", port: int = 3333) -> None:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as sock:
        sock.connect((host, port))

        # Send FlatBuffer
        sock.sendall(build_panel_info_request())

        # Receive FlatBuffer reply
        reply_bytes = recv_flatbuffer(sock)
        reply = Command.Command.GetRootAs(reply_bytes, 0)
        data_type = reply.DataType()
        if data_type == Data.Data().PanelInfoReply:
            panel_info = PanelInfoReply.PanelInfoReply()
            panel_info.Init(reply.Data().Bytes, reply.Data().Pos)
            panel_width = panel_info.Width()
            panel_height = panel_info.Height()
            print(f"Detected panel with width of {panel_width} and height of {panel_height}")

if __name__ == "__main__":
    run_client()

