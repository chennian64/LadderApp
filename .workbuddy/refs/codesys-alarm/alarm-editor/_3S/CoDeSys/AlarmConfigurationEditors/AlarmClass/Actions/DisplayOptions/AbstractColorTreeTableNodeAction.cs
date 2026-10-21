using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.DisplayOptions;

internal abstract class AbstractColorTreeTableNodeAction : AbstractDisplayOptionsTreeTableNodeAction
{
	protected INullableColor _oldColor;

	protected INullableColor _newColor;

	internal AbstractColorTreeTableNodeAction(DisplayOptionsTreeTableNode node, int iRow, int iCol, object value, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(node, iRow, iCol, value, alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		if (value is Color color)
		{
			if (color.IsEmpty)
			{
				_newColor = null;
			}
			else
			{
				_newColor = APEnvironment.CreateNullableColor();
				_newColor.Color = (Color)value;
			}
			_bUndoRedoPossible = true;
		}
	}
}
