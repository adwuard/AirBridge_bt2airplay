// TuyaOpen IDE reads this array as a static literal. Keep application logic outside this file.
export const deviceSchema = [
  {
    attr: 0, canTrigger: false, code: 'command', defaultRecommend: true,
    editPermission: false, executable: true, extContent: '', iconname: '',
    id: 101, mode: 'wr', name: 'Command',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'ack', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 102, mode: 'ro', name: 'Acknowledgment',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'state', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 103, mode: 'ro', name: 'Device status',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'bt_1', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 104, mode: 'ro', name: 'Paired phones 1',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'bt_2', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 105, mode: 'ro', name: 'Paired phones 2',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'bt_3', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 106, mode: 'ro', name: 'Paired phones 3',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'bt_4', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 107, mode: 'ro', name: 'Paired phones 4',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'sp_1', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 108, mode: 'ro', name: 'Speakers 1',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'sp_2', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 109, mode: 'ro', name: 'Speakers 2',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'sp_3', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 110, mode: 'ro', name: 'Speakers 3',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'sp_4', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 111, mode: 'ro', name: 'Speakers 4',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'sp_5', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 112, mode: 'ro', name: 'Speakers 5',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'sp_6', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 113, mode: 'ro', name: 'Speakers 6',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'output', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 114, mode: 'ro', name: 'Saved speakers',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
] as const;

export const deviceSchemaMap = Object.fromEntries(deviceSchema.map(dp => [dp.code, dp]));
