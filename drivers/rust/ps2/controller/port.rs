use super::{send_command, write_data, read_data};

/* Very bare bones device identity */
#[derive(Copy, Clone)]
pub enum DeviceIdentity {
    None,
    Keyboard,
    Mouse
}

#[derive(Copy, Clone)]
pub struct Port {
    pub num: u8,
    pub enabled: bool,
    pub device_connected: bool,
    pub device_id: DeviceIdentity
}

impl Port {
    pub const fn create(num: u8) -> Self {
        Self {
            num: num,
            enabled: false,
            device_connected: false,
            device_id: DeviceIdentity::None
        }
    }

    /* TODO: Read/Write from individual port keeping in mind port number */
}
