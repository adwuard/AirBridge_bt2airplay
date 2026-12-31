import React from 'react';
import { initPanelEnvironment } from '@ray-js/ray';
import './app.less';

initPanelEnvironment({ useDefaultOffline: false });

export default class App extends React.Component {
  onLaunch() {}
  onShow() {}
  onHide() {}
  render() { return this.props.children; }
}
