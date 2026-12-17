"""Losslessly emit indexed rows of little-endian RGB565 or packed palette bytes."""


def pack_rows(values, width, sample_bytes):
    values = list(map(int, values))
    if not values or width < 1 or len(values) % width or sample_bytes not in (1, 2):
        raise ValueError("Expected complete rows of 8-bit or 16-bit pixels")
    data = bytearray()
    offsets = [0]
    for first in range(0, len(values), width):
        row = values[first:first + width]

        def is_repeat(index):
            return index + 2 < width and row[index] == row[index + 1] == row[index + 2]

        index = 0
        while index < width:
            begin = index
            if is_repeat(index):
                value = row[index]
                index += 3
                while index < width and index - begin < 128 and row[index] == value:
                    index += 1
                data.append(128 | (index - begin - 1))
                data.extend(value.to_bytes(sample_bytes, "little"))
            else:
                index += 1
                while index < width and index - begin < 128 and not is_repeat(index):
                    index += 1
                data.append(index - begin - 1)
                for value in row[begin:index]:
                    data.extend(value.to_bytes(sample_bytes, "little"))
        offsets.append(len(data))
    return data, offsets


def packed_image(name, values, width=320, sample_bytes=2):
    data, offsets = pack_rows(values, width, sample_bytes)

    def array(ctype, suffix, numbers):
        lines = [",".join(map(str, numbers[i:i + 24])) + "," for i in range(0, len(numbers), 24)]
        return f"static const {ctype} {name}{suffix}[] = {{\n" + "\n".join(lines) + "\n};\n"

    pixel = f"uint{8 * sample_bytes}_t"
    return (array("uint8_t", "Data", data) + array("uint32_t", "Offsets", offsets)
            + f"const PackedRows::Image<{pixel}> {name}{{{name}Data,{name}Offsets}};\n")
