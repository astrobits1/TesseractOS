/* Provide an abstraction for creating single reference static global variables
 * for drivers and other systems in rust using RefCell */

use core::cell::RefCell;
use core::cell::RefMut;

pub struct Global<T>(RefCell<T>);

unsafe impl<T> Sync for Global<T> {}

impl<T> Global<T> {
    pub const fn create(value: T) -> Self {
        Self(RefCell::new(value))
    }

    pub fn borrow_mut(&self) -> RefMut<'_,T> {
        self.0.borrow_mut()
    }
}
