namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands;

internal interface IExportColumn
{
	EExportColumns ColumnType { get; }

	string ColumnHeader { get; }

	object Data { get; }
}
