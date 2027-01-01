import { t } from '../../i18n';
import React from 'react';
import { Image, Text, View } from '@ray-js/ray';
import { art } from '../../art';

export type Picture = keyof typeof art;
export function Icon({ name, size = '' }: { name: Picture; size?: string }) {
  return <Image mode="aspectFit" className={'icon ' + size} src={art[name]} />;
}

type Action = {
  label: string; tap: () => void; icon?: Picture; hiddenLabel?: boolean;
  disabled?: boolean; variant?: string; children?: React.ReactNode;
};
export function Button({ label, tap, icon, disabled, variant = '', hiddenLabel, children }: Action) {
  return <View className={'press btn ' + variant + (disabled ? ' disabled' : '')}
    aria-label={label} onClick={() => { if (!disabled) tap(); }}>
    {icon && <Icon name={icon} />}
    {!hiddenLabel && <Text>{label}</Text>}
    {children}
  </View>;
}

export function Heading({ title, back, children }: { title: string; back: () => void; children?: React.ReactNode }) {
  return <View className="row heading">
    <Button label={t("Back")} icon="back" hiddenLabel variant="circle" tap={back} />
    <Text className="sectionTitle expand">{title}</Text>
    {children}
  </View>;
}

export function Equalizer() {
  return <View className="row eq">{[1,2,3,4,5].map(n =>
    <View key={n} className={'eqbar eq' + n} />)}</View>;
}
