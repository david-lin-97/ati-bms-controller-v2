/**
 * Add gobals here
 */
var seconds 	= null;
var wifiConnectInterval = null;
var controllerId = null;
var totalCells = null;

/**
 * Initialize functions here.
 */
$(document).ready(function(){
	getUpdateStatus();		
	getConnectInfo();
	getHardwareSettingsInfo();		
	startCellDataReadingInterval();	
	startgetSystemFaultInterval();	
});   

/**
 * Posts the firmware udpate status.
 */
function getUpdateStatus() 
{
    var xhr = new XMLHttpRequest();
    var requestURL = "/OTAstatus";
    xhr.open('POST', requestURL, false);
    xhr.send('ota_update_status');

    if (xhr.readyState == 4 && xhr.status == 200) 
	{		
        var response = JSON.parse(xhr.responseText);						
	 	document.getElementById("latest_firmware").innerHTML = response.firware_ver + " Build date:" + response.compile_date + " - "+response.compile_time;
		document.getElementById("latest_radio_firmware").innerHTML = response.radio_firmware_ver;
		
		if (response.dummy_data == 1){
			document.getElementById("index_title").innerHTML = "Socius Technology - Dummy data!!!";
			document.getElementById("index_title").style.color = '#FF0000';
		} else {
			document.getElementById("index_title").innerHTML = "Socius Technology";
		}
		
    }
}

/**
 * Gets the connection information for displaying on the web page.
 */
function getConnectInfo()
{
	$.getJSON('/wifiConnectInfo', function(data)
	{
		$("#connected_ap_label").html("Connected to: ");
		$("#connected_ap").text(data["ap"]);
		
		$("#ip_address_label").html("IP Address: ");
		$("#wifi_connect_ip").text(data["ip"]);
		
		$("#netmask_label").html("Netmask: ");
		$("#wifi_connect_netmask").text(data["netmask"]);
		
		$("#gateway_label").html("Gateway: ");
		$("#wifi_connect_gw").text(data["gw"]);
		
		$("#rssi_label").html("RSSI: ");
		$("#rssi").text(data["rssi"]);						
							
	});
	
	
}


/**
 * Gets the hardware settings for displaying on the web page.
 */
function getHardwareSettingsInfo()
{
	$.getJSON('/hardwareSettingsInfo', function(data)
	{
		
		
		$("#total_cells_id_label").html("Total cells: ");
		$("#total_cells_id").text(data["tc"]);
		totalCells = data["tc"];
		
		$("#controller_id_label").html("Controller Id: ");
		$("#controller_id").text(data["ci"]);
		controllerId = data["ci"];
			
		$("#external_serial_type_label").html("External Serial comm type: ");
		$("#external_serial_type_id").text(data["est"]);
		
		$("#power_supply_type_label").html("Power supply type: ");
		$("#power_supply_type_id").text(data["pst"]);
		
		$("#current_sensory_type_label").html("Current sensor type: ");
		$("#current_sensory_type_id").text(data["cst"]+"-AMP");		

		$("#current_sensor_multiplier_label").html("Current sensor multiplier: ");
		$("#current_sensor_multiplier_id").text(data["csm"]);
		
		$("#down_port_label").html("Down port status: ");
		$("#down_port_id").text(data["dps"]);
		
		$("#auto_terminator_label").html("Auto Terminator status: ");
		$("#auto_terminator_id").text(data["ats"]);		
		
		const bpu_comm_status = document.getElementById('bpu_comm_status_id');
		$("#bpu_comm_status_id_label").html("Bpu communication status: ");
		$("#bpu_comm_status_id").text(data["bcs"]);		
		if (bpu_comm_status.textContent !== "Connected") {
	  	    bpu_comm_status.style.color = '#FF0000';			
	    } else {
		    bpu_comm_status.style.color = '#0272B7';			
	    }			

		//bpu_comm_status.style.color = bpu_comm_status.textContent !== "Connected" ? '#FF0000': '#0272B7';  						
	});
		
}

/**
 * Restart the controller without changing any hardware settings.
 */
function restartController()
{
	
	if(!confirm('Restarting controller module?')){
		e.preventDefault();
	}	
	var serialTypeOption = "default";	
	var powerTypeOption  = "default";
	var currentSensorTypeOption  = "default";
	var currentSensorMultiplierOption  = "default";
	
	$.ajax({
		url: '/restartController',
		dataType: 'json',
		method: 'POST',
		cache: false,
		headers: {'serial-type-option': serialTypeOption, 'power-type-option': powerTypeOption, 'current-sensor-type-option' : currentSensorTypeOption, 'current-sensor-multiplier-option': currentSensorMultiplierOption},
		data: {'timestamp': Date.now()}
	});
	
	setTimeout(getRestartUpdateStatus, 2000);		
	
}

function identifyController()
{
	
	$.ajax({
		url: '/api?command=idt&param1='+controllerId+'&param2=0&param3=100',
		dataType: 'json',
		method: 'POST',
		cache: false,		
		data: {'timestamp': Date.now()}
	});	
}

/**
 * Posts the restart udpate status.
 */
function getRestartUpdateStatus() 
{
    var xhr = new XMLHttpRequest();
    var requestURL = "/restartUpdateStatus";
    xhr.open('POST', requestURL, false);
    xhr.send('restart_update_status');

    if (xhr.readyState == 4 && xhr.status == 200) 
	{		
        var response = JSON.parse(xhr.responseText);							 
		
        if (response.restart_update_status == 1) 
		{
    		// Set the countdown timer time
            restart_seconds = 5;
            // Start the countdown timer
            restartTimer();
        } 
        else if (response.restart_update_status == -1)
		{
            document.getElementById("restart_update_status").innerHTML = "!!! Failed to restart !!!";
        }
    }
}

/**
 * Displays the reboot countdown.
 */
function restartTimer() 
{	
    document.getElementById("restart_update_status").innerHTML = "This page will close shortly, Rebooting in: " + restart_seconds;

    if (--restart_seconds == 0) 
	{
        clearTimeout(restartTimerVar);
        window.location.reload();
    } 
	else 
	{
        restartTimerVar = setTimeout(restartTimer, 1000);
    }
}

function startCellDataReadingInterval()
{
	getCellData();		
	setInterval(getCellData, 30000);	
}

function getBpuCommStatus(){
	
}

function getCellData() {
  // Use $.getJSON() to retrieve the JSON data
  $.getJSON('/updateCellData', function (data) {
    //console.log(data);
    // Get a reference to the table body element
    const tableBody = document.getElementById('tableBody');

    // Loop through the data and create a row for each item
    data.forEach(item => {
    // Create a new table row element
    const row = document.getElementById('row-' + item.cell_id);

    // Check if the row exists
      if (row) {
      	// Get the table data elements for the cell, resistance, temperature, shunt status, and cell loop columns
        const colCell = row.cells[1];
        const colResistance = row.cells[2];
        const colTemperature = row.cells[3];
        const colShuntStatus = row.cells[4];
        const colCellLoop = row.cells[5];

        // Check if the cell, resistance, temperature, shunt status, or cell loop has changed
        if (colCell.textContent !== item.cell) {
            colCell.textContent = item.cell;          
        } 
		
        if (colResistance.textContent !== item.resistance) {
            colResistance.textContent = item.resistance;          
	    }
		
        if (colTemperature.textContent !== item.temperature) {
            colTemperature.textContent = item.temperature;         
	    }
		
        if (colShuntStatus.textContent !== item.shunt_status) {   
            colShuntStatus.textContent = item.shunt_status;
	    
            if (colShuntStatus.textContent !== "INACTIVE") {
		 	    colShuntStatus.style.color = '#FF0000';			
		    } else {
			    colShuntStatus.style.color = '#0272B7';
		    }
        }

        if (colCellLoop.textContent !== item.cell_loop) {
            colCellLoop.textContent = item.cell_loop;

		    if (colCellLoop.textContent !== "INACTIVE") {
		  	    colCellLoop.style.color = '#FF0000';			
		    } else {
			    colCellLoop.style.color = '#0272B7';
		    }			
        }
      // If the row does not exist yet.
      } else {
        // Create a new row for the item and append it to the table
        const newRow = tableBody.insertRow();
        newRow.id = 'row-' + item.cell_id;

        // Create the table data elements for the cell ID, cell, resistance, temperature, shunt status, and cell loop columns
        const colCellId = newRow.insertCell();
        colCellId.textContent = item.cell_id;

        const colCell = newRow.insertCell();
        colCell.textContent = item.cell;

        const colResistance = newRow.insertCell();
        colResistance.textContent = item.resistance;

        const colTemperature = newRow.insertCell();
        colTemperature.textContent = item.temperature;

        const colShuntStatus = newRow.insertCell();
        colShuntStatus.textContent = item.shunt_status;
        if (colShuntStatus.textContent !== "INACTIVE") {
		  	colShuntStatus.style.color = '#FF0000';			
		} else {
			colShuntStatus.style.color = '#0272B7';
		}

        const colCellLoop = newRow.insertCell();
        colCellLoop.textContent = item.cell_loop;
        if (colCellLoop.textContent !== "INACTIVE") {
		  	colCellLoop.style.color = '#FF0000';			
		  } else {
			colCellLoop.style.color = '#0272B7';
		}
		
		const colReset = newRow.insertCell();
		var button = document.createElement('button');
		button.setAttribute('type', 'button');
		button.innerHTML = "Reset";
		colReset.appendChild(button);
				
		var createClickHandler = function(){
			return function(){
				resetCell(item.cell_id);				
			};
		};
		
		//colReset.onclick = createClickHandler();
		button.onclick = createClickHandler();	
		
		
		const colIdentify = newRow.insertCell();
		var buttonIdt = document.createElement('button');
		buttonIdt.setAttribute('type', 'button');
		buttonIdt.innerHTML = "Identify";
		colIdentify.appendChild(buttonIdt);
				
		var createClickHandlerIdt = function(){
			return function(){
				identifyCell(item.cell_id);				
			};
		};
				
		buttonIdt.onclick = createClickHandlerIdt();											

      }
    });
  })
    .fail(function (error) {
      console.error(error);
    });
}


function resetCell(id)
{	
	if(!confirm('Resetting cell id:'+id+' ?')){
		e.preventDefault();
	}
	$.ajax({
	url: '/api?command=rst&param1='+controllerId+'&param2='+id,
	dataType: 'json',
	method: 'POST',
	cache: false,		
	data: {'timestamp': Date.now()}
	});	
}

function identifyCell(id)
{		
	$.ajax({
	url: '/api?command=idt&param1='+controllerId+'&param2='+id+'&param3='+60,
	dataType: 'json',
	method: 'POST',
	cache: false,		
	data: {'timestamp': Date.now()}
	});	
}

function resetCells()
{
	if(!confirm('Resetting all cells?')){
		e.preventDefault();
	}		
	$.ajax({
		url: '/api?command=rst&param1='+controllerId+'&param2=0',
		dataType: 'json',
		method: 'POST',
		cache: false,		
		data: {'timestamp': Date.now()}
	});	
}


function startgetSystemFaultInterval()
{
	getSystemFault();	
	setInterval(getSystemFault, 5000);	
}

function getSystemFault() {
  // Use $.getJSON() to retrieve the JSON data
  $.getJSON('/getSystemFault', function (data) {
    //console.log(data);
    // Get a reference to the table body element
	const tableBody = document.getElementById('systemFaultTable');	
	//tableBody.style.textAlign = "left";	
	
	// Loop through the data and create a row for each item
    data.forEach(item => {    
    // Create a new table row element
	    const row = document.getElementById(item.system_fault_id);	
	
		if (row) {		
			const colSystemFaultStatus = row.cells[1];
			const colSystemFaultDesc = row.cells[2];
			
			colSystemFaultStatus.textContent = item.system_fault_status;
			if (colSystemFaultStatus.textContent !== "Pass"){
				colSystemFaultStatus.style.color = '#FF0000';
			}else{
				colSystemFaultStatus.style.color = '#0272B7';
			}
					
			colSystemFaultDesc.textContent = item.system_fault_description;
		     
			
		} else {
			const newRow = tableBody.insertRow();
		    newRow.id = item.system_fault_id;
		
			const colSystemFaultTitle = newRow.insertCell();
		    colSystemFaultTitle.textContent = item.system_fault_title;
			colSystemFaultTitle.style.textAlign ="left";
		
			const colSystemFaultStatus = newRow.insertCell();
		    colSystemFaultStatus.textContent = item.system_fault_status;
			colSystemFaultStatus.style.textAlign ="left";
		
			if (colSystemFaultStatus.textContent !== "Pass"){
				colSystemFaultStatus.style.color = '#FF0000';
			}else{
				colSystemFaultStatus.style.color = '#0272B7';
			}
		
			const colSystemFaultDesc = newRow.insertCell();
		    colSystemFaultDesc.textContent = item.system_fault_description;		
			colSystemFaultDesc.style.textAlign ="left";			
		}
	
	
	});
    

  })
    .fail(function (error) {
      console.error(error);
    });
}


/*
function clearTable(){
	while (tableBody.firstChild){
		tableBody.removeChild(tableBody.firstChild);
	}
}
*/


/*
function resetCell()
{
	cellId = $("#reset_cell_id").val();
	if (cellId > totalCells)
	{
		alert("Invalid cell id!");
	}
	
	$.ajax({
		url: '/api?command=rst&param1='+controllerId+'&param2='+cellId,
		dataType: 'json',
		method: 'POST',
		cache: false,		
		data: {'timestamp': Date.now()}
	});	
	
}
*/



