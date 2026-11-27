//! A test card to check placement and colours without a picture: hues from left to right, darker towards the bottom,
//! a white border, and a coloured square in three corners (red top-left, green top-right, blue bottom-left).

pub fn draw(width: usize, height: usize) -> Vec<u8> {
    let mut rgb = vec![0u8; width * height * 3];
    let corner = (height / 8).clamp(2, 8);
    for y in 0..height {
        for x in 0..width {
            let border = x == 0 || y == 0 || x + 1 == width || y + 1 == height;
            let left = x < corner + 1 && x > 0;
            let right = x + corner + 1 >= width && x + 1 < width;
            let top = y < corner + 1 && y > 0;
            let bottom = y + corner + 1 >= height && y + 1 < height;
            let color = if border {
                [255, 255, 255]
            } else if left && top {
                [255, 0, 0]
            } else if right && top {
                [0, 255, 0]
            } else if left && bottom {
                [0, 0, 255]
            } else {
                let [r, g, b] = hue(x as f32 / width as f32);
                let level = 1.0 - 0.75 * y as f32 / height as f32;
                [(r * level) as u8, (g * level) as u8, (b * level) as u8]
            };
            rgb[(y * width + x) * 3..][..3].copy_from_slice(&color);
        }
    }
    rgb
}

/// Full saturation and value, `h` in [0, 1).
fn hue(h: f32) -> [f32; 3] {
    let f = |n: f32| {
        let k = (n + h * 6.0) % 6.0;
        255.0 * (1.0 - k.min(4.0 - k).clamp(0.0, 1.0))
    };
    [f(5.0), f(3.0), f(1.0)]
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn corners_and_border() {
        let (w, h) = (192, 64);
        let rgb = draw(w, h);
        let at = |x: usize, y: usize| [rgb[(y * w + x) * 3], rgb[(y * w + x) * 3 + 1], rgb[(y * w + x) * 3 + 2]];
        assert_eq!(rgb.len(), w * h * 3);
        assert_eq!(at(0, 0), [255, 255, 255]);
        assert_eq!(at(191, 63), [255, 255, 255]);
        assert_eq!(at(2, 2), [255, 0, 0]);
        assert_eq!(at(189, 2), [0, 255, 0]);
        assert_eq!(at(2, 61), [0, 0, 255]);
        assert_eq!(at(96, 32)[0..2], [0, 159]); // cyan in the middle, 62.5 % bright
    }
}
