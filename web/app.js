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


// Native details handles Enter/Space; dismiss header disclosures consistently.
const headerMenus = document.querySelectorAll('.site-header details');
document.addEventListener('click', event => {
  headerMenus.forEach(menu => {
    if (menu.open && (!menu.contains(event.target) || event.target.closest('a'))) menu.open = false;
  });
});
document.addEventListener('focusin', event => {
  headerMenus.forEach(menu => {
    if (menu.open && !menu.contains(event.target)) menu.open = false;
  });
});
document.addEventListener('keydown', event => {
  if (event.key !== 'Escape') return;
  headerMenus.forEach(menu => {
    if (!menu.open) return;
    const restoreFocus = menu.contains(document.activeElement);
    menu.open = false;
    if (restoreFocus) menu.querySelector('summary')?.focus();
  });
});


const contactsDialog = document.querySelector('#contacts-dialog');
document.addEventListener('click', event => {
  if (event.target.closest('[data-open-contacts]') && contactsDialog) {
    if (!contactsDialog.open) contactsDialog.showModal();
  }
  if (event.target.closest('[data-close-contacts]') && contactsDialog) contactsDialog.close();
});
if (contactsDialog) contactsDialog.addEventListener('click', event => {
  if (event.target !== contactsDialog) return;
  const box = contactsDialog.getBoundingClientRect();
  if (event.clientX < box.left || event.clientX > box.right || event.clientY < box.top || event.clientY > box.bottom) contactsDialog.close();
});
document.addEventListener('change', event => {
  const input = event.target;
  if (!input.matches('[data-photo-input]')) return;
  const field = input.closest('.photo-upload');
  const preview = field.querySelector('[data-photo-preview]');
  const status = field.querySelector('[data-photo-status]');
  if (preview.dataset.objectUrl) URL.revokeObjectURL(preview.dataset.objectUrl);
  preview.hidden = true;
  preview.removeAttribute('src');
  const file = input.files[0];
  const hint = 'JPG или PNG, до 2 МБ и 4096 × 4096 пикселей. Можно добавить позже.';
  status.textContent = hint;
  if (!file) return;
  if (!['image/jpeg', 'image/png'].includes(file.type) || file.size > 2 * 1024 * 1024) {
    input.value = '';
    status.textContent = 'Фотография не прикреплена: выберите JPG или PNG размером до 2 МБ.';
    return;
  }
  const objectUrl = URL.createObjectURL(file);
  preview.dataset.objectUrl = objectUrl;
  const reject = () => {
    URL.revokeObjectURL(objectUrl);
    preview.hidden = true;
    input.value = '';
    status.textContent = 'Фотография не прикреплена: нужен корректный JPG или PNG до 4096 × 4096 пикселей.';
  };
  preview.onload = () => {
    if (preview.naturalWidth > 4096 || preview.naturalHeight > 4096) reject();
    else { preview.hidden = false; status.textContent = 'Фотография выбрана. Сохраните карточку преподавателя.'; }
  };
  preview.onerror = reject;
  preview.src = objectUrl;
});
