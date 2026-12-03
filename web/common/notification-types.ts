/* The notification types: the number notify and notify_timed take, the core's name, the label shown. The same as
   kNotificationTypeValues and kNotificationTypeNames (components/zilloscope/types.h): tests/tools/test_core_tables.py
   checks them */
export const NOTIFICATION_TYPES: readonly (readonly [value: string, name: string, label: string])[] = [
  ['0', 'info', 'info'],
  ['1', 'warning', 'warning'],
  ['2', 'alert', 'alert'],
  ['4', 'text', 'text only'],
];
