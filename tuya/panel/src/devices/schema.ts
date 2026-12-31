// TuyaOpen IDE reads this array as a static literal. Keep application logic outside this file.
export const deviceSchema = [
  {
    attr: 0, canTrigger: false, code: 'command', defaultRecommend: true,
    editPermission: false, executable: true, extContent: '', iconname: '',
    id: 101, mode: 'wr', name: '操作指令',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'ack', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 102, mode: 'ro', name: '指令回执',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'state', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 103, mode: 'ro', name: '设备状态',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'bt_1', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 104, mode: 'ro', name: '配对手机 1',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'bt_2', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 105, mode: 'ro', name: '配对手机 2',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'bt_3', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 106, mode: 'ro', name: '配对手机 3',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'bt_4', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 107, mode: 'ro', name: '配对手机 4',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'sp_1', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 108, mode: 'ro', name: '音箱 1',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'sp_2', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 109, mode: 'ro', name: '音箱 2',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'sp_3', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 110, mode: 'ro', name: '音箱 3',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'sp_4', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 111, mode: 'ro', name: '音箱 4',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'sp_5', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 112, mode: 'ro', name: '音箱 5',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'sp_6', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 113, mode: 'ro', name: '音箱 6',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
  {
    attr: 0, canTrigger: true, code: 'output', defaultRecommend: true,
    editPermission: false, executable: false, extContent: '', iconname: '',
    id: 114, mode: 'ro', name: '已保存音箱',
    property: { type: 'string', maxlen: 255 }, type: 'obj',
  },
] as const;

export const deviceSchemaMap = Object.fromEntries(deviceSchema.map(dp => [dp.code, dp]));
