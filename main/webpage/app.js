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
	hideStaticIpLabelDefault();
	getConnectInfo();
	getHardwareSettingsInfo();		
	startCellDataReadingInterval();	
	$("#connect_wifi").on("click", function(){
		checkCredentials();
	}); 
	$("#disconnect_wifi").on("click", function(){
		disconnectWifi();
	}); 
	getSystemFault();	
});   

/**
 * Gets file name and size for display on the web page.
 */        
function getFileInfo() 
{
    var x = document.getElementById("selected_file");
    var file = x.files[0];

    document.getElementById("file_info").innerHTML = "<h4>File: " + file.name + "<br>" + "Size: " + file.size + " bytes</h4>";
}

/**
 * Handles the firmware update.
 */
function updateFirmware() 
{
    // Form Data
    var formData = new FormData();
    var fileSelect = document.getElementById("selected_file");
    
    if (fileSelect.files && fileSelect.files.length == 1) 
	{
        var file = fileSelect.files[0];
        formData.set("file", file, file.name);
        document.getElementById("ota_update_status").innerHTML = "Uploading " + file.name + ", Firmware Update in Progress...";

        // Http Request
        var request = new XMLHttpRequest();

        request.upload.addEventListener("progress", updateProgress);
        request.open('POST', "/OTAupdate");
        request.responseType = "blob";
        request.send(formData);
    } 
	else 
	{
        window.alert('Select A File First')
    }
}

/**
 * Progress on transfers from the server to the client (downloads).
 */
function updateProgress(oEvent) 
{
    if (oEvent.lengthComputable) 
	{
        getUpdateStatus();
    } 
	else 
	{
        window.alert('total size is unknown')
    }
}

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
						
	 	document.getElementById("latest_firmware").innerHTML = response.firware_ver + " Build date:" + response.compile_date

		// If flashing was complete it will return a 1, else -1
		// A return of 0 is just for information on the Latest Firmware request
        if (response.ota_update_status == 1) 
		{
    		// Set the countdown timer time
            seconds = 5;
            // Start the countdown timer
            otaRebootTimer();
        } 
        else if (response.ota_update_status == -1)
		{
            document.getElementById("ota_update_status").innerHTML = "!!! Upload Error !!!";
        }
    }
}

/**
 * Displays the reboot countdown.
 */
function otaRebootTimer() 
{	
    document.getElementById("ota_update_status").innerHTML = "OTA Firmware Update Complete. This page will close shortly, Rebooting in: " + seconds;

    if (--seconds == 0) 
	{
        clearTimeout(otaTimerVar);
        window.location.reload();
    } 
	else 
	{
        otaTimerVar = setTimeout(otaRebootTimer, 1000);
    }
}


/**
 * Clears the connection status interval.
 */
function stopWifiConnectStatusInterval()
{
	if (wifiConnectInterval != null)
	{
		clearInterval(wifiConnectInterval);
		wifiConnectInterval = null;
	}
}

/**
 * Gets the WiFi connection status.
 */
function getWifiConnectStatus()
{
	var xhr = new XMLHttpRequest();
	var requestURL = "/wifiConnectStatus";
	xhr.open('POST', requestURL, false);
	xhr.send('wifi_connect_status');
	
	if (xhr.readyState == 4 && xhr.status == 200)
	{
		var response = JSON.parse(xhr.responseText);
		
		document.getElementById("wifi_connect_status").innerHTML = "Connecting...";
		
		if (response.wifi_connect_status == 2)
		{
			document.getElementById("wifi_connect_status").innerHTML = "<h4 class='rd'>Failed to Connect. Please check your AP credentials and compatibility</h4>";
			stopWifiConnectStatusInterval();
		}
		else if (response.wifi_connect_status == 3)
		{
			document.getElementById("wifi_connect_status").innerHTML = "<h4 class='gr'>Connection Success!</h4>";
			stopWifiConnectStatusInterval();
			getConnectInfo();			
		}
	}
}

/**
 * Starts the interval for checking the connection status.
 */
function startWifiConnectStatusInterval()
{
	wifiConnectInterval = setInterval(getWifiConnectStatus, 2800);
}

/**
 * Connect WiFi function called using the SSID and password entered into the text fields.
 */
function connectWifi()
{
	// Get the SSID and password
	selectedSSID = $("#connect_ssid").val();
	pwd = $("#connect_pass").val();
	isStaticEnabled = $("#Static_Enabled_id").val();	
	staticip = $("#static_id").val();
	netmask = $("#netmask_id").val();
	gateway = $("#gateway_id").val();
	
	$.ajax({
		url: '/wifiConnect',
		dataType: 'json',
		method: 'POST',
		cache: false,
		headers: {'my-connect-ssid': selectedSSID, 'my-connect-pwd': pwd, 'my-connect-static_ip':staticip, 'my-connect-netmask':netmask, 'my-connect-gateway':gateway },
		data: {'timestamp': Date.now()}
	});
	
	startWifiConnectStatusInterval();
}

/**
 * Checks credentials on connect_wifi button click.
 */
function checkCredentials()
{
	errorList = "";
	credsOk = true;
	
	selectedSSID = $("#connect_ssid").val();
	pwd = $("#connect_pass").val();
	
	if (selectedSSID == "")
	{
		errorList += "<h4 class='rd'>SSID cannot be empty!</h4>";
		credsOk = false;
	}
	if (pwd == "")
	{
		errorList += "<h4 class='rd'>Password cannot be empty!</h4>";
		credsOk = false;
	}
	
	if (credsOk == false)
	{
		$("#wifi_connect_credentials_errors").html(errorList);
	}
	else
	{
		$("#wifi_connect_credentials_errors").html("");
		connectWifi();    
	}
}

/**
 * Shows the WiFi password if the box is checked.
 */
function showPassword()
{
	var x = document.getElementById("connect_pass");
	if (x.type === "password")
	{
		x.type = "text";
	}
	else
	{
		x.type = "password";
	}
}

/**
 * Shows / Hide the static ip, subnet mask and gateway
 */
function showStaticIpLabel(checked)
{
		if (checked === true){
			$("#static_id").fadeIn();
			$("#netmask_id").fadeIn();
			$("#gateway_id").fadeIn();
		} else {
			$("#static_id").fadeOut();
			$("#netmask_id").fadeOut();
			$("#gateway_id").fadeOut();
		}
}
/**
 * Hide the static ip, subnet mask and gateway by default
 */
function hideStaticIpLabelDefault()
{
	$("#static_id").fadeOut();
	$("#netmask_id").fadeOut();
	$("#gateway_id").fadeOut();		
}

/**
 * Static ip address checkbox.
 */
function staticIpAddressEnable()
{
	var y = document.querySelector('dhcp_enable_checkbox_id') !== null;
	console.log(y);		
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
					
		document.getElementById('disconnect_wifi').style.display = 'block';
	});
	
	
}

/**
 * Disconnects Wifi once the disconnect button is pressed and reloads the web page.
 */
function disconnectWifi()
{
	if(!confirm('Disconnecting wifi?')){
		e.preventDefault();
	}
		
	$.ajax({
		url: '/wifiDisconnect',
		dataType: 'json',
		method: 'DELETE',
		cache: false,
		data: { 'timestamp': Date.now() }
	});
	// Update the web page
	setTimeout("location.reload(true);", 2000);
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
					
		
	});
		
}

/**
 * Retrieves the selected data options and restarts the controller module
 */
function restartController()
{
	
	if(!confirm('Restarting controller module?')){
		e.preventDefault();
	}	
	var serialTypeOption = document.getElementById("serialType_id").value;	
	var powerTypeOption  = document.getElementById("powerType_id").value;
	var currentSensorTypeOption  = document.getElementById("current_sensor_type_id").value;
	var currentSensorMultiplierOption  = document.getElementById("current_sensor_multiplier_select_id").value;
	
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

function startPairing()
{
	if(!confirm('This will start radio and cell pairing.\n Proceed?')){
		e.preventDefault();
	}		
	$.ajax({
		url: '/api?command=pst&param1='+controllerId+'&param2=0',
		dataType: 'json',
		method: 'POST',
		cache: false,		
		data: {'timestamp': Date.now()}
	});	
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


function getSystemFault() {
  // Use $.getJSON() to retrieve the JSON data
  $.getJSON('/getSystemFault', function (data) {
    //console.log(data);
    // Get a reference to the table body element
    const tableBody = document.getElementById('systemFaultTable');	

	const newRow = tableBody.insertRow();
    newRow.id = 'checksumError';

	const colSystemFaultId = newRow.insertCell();
    colSystemFaultId.textContent = "Checksum error";

	const colSystemFaultStatus = newRow.insertCell();
    colSystemFaultStatus.textContent = data.check_sum_satus;

	if (colSystemFaultStatus.textContent !== "INACTIVE"){
		colSystemFaultStatus.style.color = '#FF0000';
	}else{
		colSystemFaultStatus.style.color = '#0272B7';
	}

	const colSystemFaultDesc = newRow.insertCell();
    colSystemFaultDesc.textContent = 'check sum counter:'+data.check_sum_counter;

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



