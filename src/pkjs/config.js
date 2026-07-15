module.exports = [
  {
    type: 'heading',
    defaultValue: 'Meyer Objects'
  },
  {
    type: 'text',
    defaultValue: 'Configure the shake-to-show digital info window and second hand below.'
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: 'Watch Face'
      },
      {
        type: 'toggle',
        messageKey: 'ShowSecondHand',
        label: 'Show second hand',
        defaultValue: false
      }
    ]
  },
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: 'Digital Info Window'
      },
      {
        type: 'select',
        messageKey: 'DigitalWatch',
        label: 'On shake/tap',
        defaultValue: '0',
        options: [
          { label: 'Show briefly (auto-hide)', value: '0' },
          { label: 'Stick until shaken again', value: '1' },
          { label: 'Disabled', value: '2' }
        ]
      }
    ]
  },
  {
    type: 'submit',
    defaultValue: 'Save'
  }
];
