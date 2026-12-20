'use strict';
const bookingDialog = document.querySelector('#booking-dialog');
document.addEventListener('click', event => {
  const close = event.target.closest('[data-close]');
  if (close && bookingDialog) bookingDialog.close();
  const button = event.target.closest('[data-book]');
  if (button && bookingDialog && typeof bookingDialog.showModal === 'function') {
    event.preventDefault();
    bookingDialog.querySelector('[name=tutor]').value = button.dataset.tutor;
    bookingDialog.querySelector('[name=slot]').value = button.dataset.slot;
    bookingDialog.querySelector('[name=subject_id]').value = button.dataset.subject;
    bookingDialog.querySelector('[data-choice]').textContent = button.dataset.label;
    bookingDialog.showModal();
  }
});
if (bookingDialog) bookingDialog.addEventListener('click', event => {
  if (event.target !== bookingDialog) return;
  const box = bookingDialog.getBoundingClientRect();
  if (event.clientX < box.left || event.clientX > box.right || event.clientY < box.top || event.clientY > box.bottom) bookingDialog.close();
});
document.addEventListener('submit', event => {
  const button = event.submitter;
  if (button?.dataset.confirm && !window.confirm(button.dataset.confirm)) event.preventDefault();
});
